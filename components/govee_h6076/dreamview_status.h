#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#ifdef USE_ESP32
#include <esp_idf_version.h>
#endif
#if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 6
#include <psa/crypto.h>
#elif defined(USE_LIBRETINY_VARIANT_RTL8720C)
#include <sodium/crypto_hash_sha256.h>
#include <sodium/utils.h>
#elif defined(USE_ESP32) || defined(USE_LIBRETINY)
#include <mbedtls/md.h>
#else
#include <openssl/evp.h>
#endif

namespace esphome::govee_h6076::protocol {

using FrAddress = std::array<uint8_t, 6>;
constexpr uint32_t DREAMVIEW_STATUS_INTERVAL_MS = 60000;
constexpr uint32_t DREAMVIEW_STATUS_TIMEOUT_MS = 3 * DREAMVIEW_STATUS_INTERVAL_MS;
constexpr uint32_t DREAMVIEW_STATUS_STARTUP_MS = 15000;

inline bool valid_fr_address(const FrAddress &address) {
  return !std::all_of(address.begin(), address.end(), [](uint8_t byte) { return byte == 0; }) &&
         !std::all_of(address.begin(), address.end(), [](uint8_t byte) { return byte == 0xFF; });
}

inline bool decode_fr_address(const uint8_t *data, size_t length, FrAddress &address) {
  if (length != 20 || data[0] != 0xAA || data[1] != 0x07 || data[2] != 0x06)
    return false;
  uint8_t sum = 0;
  for (size_t i = 0; i < length; ++i)
    sum ^= data[i];
  if (sum != 0)
    return false;
  FrAddress candidate;
  std::reverse_copy(data + 3, data + 9, candidate.begin());
  if (!valid_fr_address(candidate))
    return false;
  address = candidate;
  return true;
}

struct DreamViewStoredParticipant {
  uint8_t version{2};
  bool selected{false};
  FrAddress own{}, master{};
  std::array<uint8_t, 16> key_id{};
  bool operator==(const DreamViewStoredParticipant &other) const {
    return this->version == other.version && this->selected == other.selected && this->own == other.own &&
           this->master == other.master && this->key_id == other.key_id;
  }
};

// An offer describes the group. Only a confirmation of the participant's own
// fresh request may install that offer, including its master or release flag.
using DreamViewStatusKey = std::array<uint8_t, 32>;
using DreamViewNonce = std::array<uint8_t, 16>;
using StatusMembers = std::array<FrAddress, 5>;
constexpr uint32_t DREAMVIEW_OFFER_INTERVAL_MS = 5000;
constexpr uint32_t DREAMVIEW_CONFIRM_TIMEOUT_MS = 3000;
enum class StatusMessage : uint8_t { OFFER = 4, REQUEST = 5, CONFIRM = 6 };

// GDV/type, master address, master nonce. Offers append flags/count/members.
// Requests and confirmations append the participant address and its nonce.
constexpr size_t STATUS_PREFIX = 4 + 6 + 16;
constexpr size_t STATUS_PROOF = STATUS_PREFIX + 6 + 16;
constexpr size_t STATUS_TAG = 32;
struct DreamViewStatusPacket {
  std::array<uint8_t, STATUS_PREFIX + 2 + 5 * 6 + STATUS_TAG> bytes{};
  size_t size{0};
};

class DreamViewStatusAuth {
 public:
  void set_key(const DreamViewStatusKey &key) {
    this->key_ = key;
    this->configured_ = std::any_of(key.begin(), key.end(), [](uint8_t byte) { return byte != 0; });
    constexpr uint8_t domain[] = "DreamView stored binding v2";
    std::array<uint8_t, STATUS_TAG> digest;
    if (this->tag_(domain, sizeof(domain) - 1, digest.data()))
      std::copy_n(digest.begin(), this->key_id_.size(), this->key_id_.begin());
    else
      this->configured_ = false;
  }
  bool configured() const { return this->configured_; }
  const std::array<uint8_t, 16> &key_id() const { return this->key_id_; }
  bool sign(DreamViewStatusPacket &packet, size_t body_size) const {
    packet.size = 0;
    if (body_size > packet.bytes.size() - STATUS_TAG ||
        !this->tag_(packet.bytes.data(), body_size, packet.bytes.data() + body_size))
      return false;
    packet.size = body_size + STATUS_TAG;
    return true;
  }
  bool verify(const uint8_t *data, size_t length, StatusMessage kind) const {
    if (length < STATUS_PREFIX + STATUS_TAG || length > DreamViewStatusPacket{}.bytes.size() ||
        data[0] != 'G' || data[1] != 'D' || data[2] != 'V' || data[3] != static_cast<uint8_t>(kind))
      return false;
    const size_t body_size = length - STATUS_TAG;
    std::array<uint8_t, STATUS_TAG> expected;
    if (!this->tag_(data, body_size, expected.data()))
      return false;
    // Always compare the complete authentication tag.
    volatile uint8_t difference = 0;
    for (size_t i = 0; i < STATUS_TAG; ++i)
      difference = difference | (expected[i] ^ data[body_size + i]);
    return difference == 0;
  }

 protected:
  bool tag_(const uint8_t *data, size_t size, uint8_t *out) const {
    if (!this->configured_)
      return false;
#if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 6
    psa_key_attributes_t attrs = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attrs, PSA_KEY_TYPE_HMAC);
    psa_set_key_algorithm(&attrs, PSA_ALG_HMAC(PSA_ALG_SHA_256));
    psa_set_key_usage_flags(&attrs, PSA_KEY_USAGE_SIGN_MESSAGE);
    mbedtls_svc_key_id_t id = MBEDTLS_SVC_KEY_ID_INIT;
    const auto imported = psa_import_key(&attrs, this->key_.data(), this->key_.size(), &id);
    psa_reset_key_attributes(&attrs);
    if (imported != PSA_SUCCESS)
      return false;
    size_t written = 0;
    const auto result = psa_mac_compute(id, PSA_ALG_HMAC(PSA_ALG_SHA_256), data, size, out, STATUS_TAG, &written);
    psa_destroy_key(id);
    return result == PSA_SUCCESS && written == STATUS_TAG;
#elif defined(USE_LIBRETINY_VARIANT_RTL8720C)
    // The Noise build exports libsodium SHA-256 but omits its HMAC wrapper.
    // RFC 2104 with this protocol's fixed 32-byte key fits in one SHA-256 block.
    const auto hash_with_pad = [&](uint8_t pad_byte, const uint8_t *message, size_t length, uint8_t *digest) {
      std::array<uint8_t, 64> pad;
      pad.fill(pad_byte);
      for (size_t i = 0; i < this->key_.size(); ++i)
        pad[i] ^= this->key_[i];
      crypto_hash_sha256_state state;
      const bool ok = crypto_hash_sha256_init(&state) == 0 &&
                      crypto_hash_sha256_update(&state, pad.data(), pad.size()) == 0 &&
                      crypto_hash_sha256_update(&state, message, length) == 0 &&
                      crypto_hash_sha256_final(&state, digest) == 0;
      sodium_memzero(pad.data(), pad.size());
      sodium_memzero(&state, sizeof(state));
      return ok;
    };
    std::array<uint8_t, crypto_hash_sha256_BYTES> inner;
    static_assert(crypto_hash_sha256_BYTES == STATUS_TAG);
    const bool ok = hash_with_pad(0x36, data, size, inner.data()) &&
                    hash_with_pad(0x5C, inner.data(), inner.size(), out);
    sodium_memzero(inner.data(), inner.size());
    return ok;
#elif defined(USE_ESP32) || defined(USE_LIBRETINY)
    const auto *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    return md != nullptr && mbedtls_md_hmac(md, this->key_.data(), this->key_.size(), data, size, out) == 0;
#else
    size_t written = 0;
    return EVP_Q_mac(nullptr, "HMAC", nullptr, "SHA256", nullptr, this->key_.data(), this->key_.size(),
                     data, size, out, STATUS_TAG, &written) != nullptr && written == STATUS_TAG;
#endif
  }
  DreamViewStatusKey key_{};
  std::array<uint8_t, 16> key_id_{};
  bool configured_{false};
};

class DreamViewStatusMaster {
 public:
  void cancel() { this->active_ = false; }
  bool due(uint8_t flags, uint32_t now) const {
    return !this->active_ || this->flags_ != flags || now - this->offered_at_ >= DREAMVIEW_OFFER_INTERVAL_MS;
  }
  DreamViewStatusPacket offer(const DreamViewStatusAuth &auth, const FrAddress &master, const DreamViewNonce &nonce,
                             uint8_t flags, const StatusMembers &members, size_t count, uint32_t now) {
    DreamViewStatusPacket packet;
    this->active_ = false;
    if (!valid_fr_address(master) || count > members.size() || (flags >> 1) >= (1U << count) ||
        ((flags & 1) == 0 && flags != 0))
      return packet;
    auto &bytes = packet.bytes;
    bytes = {'G', 'D', 'V', static_cast<uint8_t>(StatusMessage::OFFER)};
    std::copy(master.begin(), master.end(), bytes.begin() + 4);
    std::copy(nonce.begin(), nonce.end(), bytes.begin() + 10);
    bytes[STATUS_PREFIX] = flags;
    bytes[STATUS_PREFIX + 1] = count;
    for (size_t i = 0; i < count; ++i)
      std::copy(members[i].begin(), members[i].end(), bytes.begin() + STATUS_PREFIX + 2 + i * 6);
    if (auth.sign(packet, STATUS_PREFIX + 2 + count * 6)) {
      this->offer_ = packet;
      this->flags_ = flags;
      this->offered_at_ = now;
      this->answered_count_ = 0;
      this->active_ = true;
    }
    return packet;
  }
  DreamViewStatusPacket answer(const DreamViewStatusAuth &auth, const uint8_t *data, size_t size, uint32_t now) {
    DreamViewStatusPacket reply;
    if (!this->active_ || now - this->offered_at_ >= DREAMVIEW_OFFER_INTERVAL_MS ||
        size != STATUS_PROOF + STATUS_TAG || !auth.verify(data, size, StatusMessage::REQUEST) ||
        !std::equal(data + 4, data + STATUS_PREFIX, this->offer_.bytes.begin() + 4))
      return reply;
    FrAddress peer;
    std::copy_n(data + STATUS_PREFIX, peer.size(), peer.begin());
    const auto end = this->answered_.begin() + this->answered_count_;
    if (!valid_fr_address(peer) || this->answered_count_ == this->answered_.size() ||
        std::find(this->answered_.begin(), end, peer) != end)
      return reply;
    std::copy_n(data, STATUS_PROOF, reply.bytes.begin());
    reply.bytes[3] = static_cast<uint8_t>(StatusMessage::CONFIRM);
    if (auth.sign(reply, STATUS_PROOF))
      this->answered_[this->answered_count_++] = peer;
    return reply;
  }

 protected:
  DreamViewStatusPacket offer_;
  // The five current peers and up to five former peers awaiting release.
  std::array<FrAddress, 10> answered_{};
  size_t answered_count_{0};
  uint32_t offered_at_{0};
  uint8_t flags_{0};
  bool active_{false};
};

struct DreamViewOfferSequence {
  uint64_t boot{0}, sequence{0};
  static DreamViewOfferSequence decode(const uint8_t *data) {
    DreamViewOfferSequence result;
    for (size_t i = 0; i < 8; ++i) {
      result.boot |= uint64_t(data[i]) << (i * 8);
      result.sequence |= uint64_t(data[8 + i]) << (i * 8);
    }
    return result;
  }
  bool newer_than(const DreamViewOfferSequence &other) const {
    return this->boot != other.boot ? this->boot > other.boot : this->sequence > other.sequence;
  }
};

class DreamViewParticipant {
 public:
  void set_address(const FrAddress &address) {
    this->address_ = address;
    this->address_known_ = valid_fr_address(address);
  }
  bool restore(const DreamViewStoredParticipant &stored, const DreamViewStatusAuth &auth) {
    if (!auth.configured() || !this->address_known_ || stored.version != 2 || stored.key_id != auth.key_id() ||
        stored.own != this->address_ ||
        !valid_fr_address(stored.master) || stored.master == this->address_)
      return false;
    this->key_id_ = stored.key_id;
    this->master_ = stored.master;
    this->selected_ = stored.selected;
    this->assigned_ = true;
    return true;
  }
  bool assigned() const { return this->assigned_; }
  DreamViewStoredParticipant stored() const { return {2, this->selected_, this->address_, this->master_, this->key_id_}; }
  template<typename NextNonce>
  DreamViewStatusPacket request(const DreamViewStatusAuth &auth, const uint8_t *data, size_t size, uint32_t now,
                               NextNonce next_nonce) {
    DreamViewStatusPacket packet;
    if (!this->address_known_ || size < STATUS_PREFIX + 2 + STATUS_TAG ||
        !auth.verify(data, size, StatusMessage::OFFER))
      return packet;
    const uint8_t count = data[STATUS_PREFIX + 1], flags = data[STATUS_PREFIX];
    if (count > 5 || size != STATUS_PREFIX + 2 + count * 6 + STATUS_TAG ||
        (flags >> 1) >= (1U << count) || ((flags & 1) == 0 && flags != 0))
      return packet;
    FrAddress master;
    std::copy_n(data + 4, master.size(), master.begin());
    if (!valid_fr_address(master) || master == this->address_ || (this->selected_ && master != this->master_))
      return packet;
    bool listed = false, running = false;
    for (size_t i = 0; i < count; ++i) {
      if (std::equal(this->address_.begin(), this->address_.end(), data + STATUS_PREFIX + 2 + i * 6)) {
        listed = true;
        running = (flags & (1U << (i + 1))) != 0;
        break;
      }
    }
    if (!listed && !(this->assigned_ && master == this->master_))
      return packet;
    const bool selected = listed && (flags & 1);
    // Idle masters cannot displace a known binding or alternate flash writes.
    if (this->assigned_ && master != this->master_ && !selected)
      return packet;
    const auto serial = DreamViewOfferSequence::decode(data + 10);
    if (master == this->master_ && this->confirmed_offer_.boot == serial.boot &&
        !serial.newer_than(this->confirmed_offer_))
      return packet;
    if (this->pending_ && now - this->requested_at_ < DREAMVIEW_CONFIRM_TIMEOUT_MS) {
      if (master != this->pending_master_ || !serial.newer_than(this->pending_offer_))
        return packet;
      // A newer offer supersedes the pending state even if the new offer merely
      // confirms our current state. A delayed acknowledgement cannot revert it.
      this->pending_ = false;
    }
    if (this->received_ && master == this->master_ && selected == this->selected_ && running == this->running_ &&
        now - this->last_received_ < DREAMVIEW_STATUS_INTERVAL_MS) {
      return packet;
    }
    DreamViewNonce nonce;
    if (!next_nonce(nonce))
      return packet;
    std::copy_n(data, STATUS_PREFIX, packet.bytes.begin());
    packet.bytes[3] = static_cast<uint8_t>(StatusMessage::REQUEST);
    std::copy(this->address_.begin(), this->address_.end(), packet.bytes.begin() + STATUS_PREFIX);
    std::copy(nonce.begin(), nonce.end(), packet.bytes.begin() + STATUS_PREFIX + 6);
    if (auth.sign(packet, STATUS_PROOF)) {
      this->request_ = packet;
      this->pending_master_ = master;
      this->pending_offer_ = serial;
      this->pending_selected_ = selected;
      this->pending_running_ = running;
      this->requested_at_ = now;
      this->pending_ = true;
    }
    return packet;
  }
  void expire(uint32_t now) {
    if (now - this->requested_at_ >= DREAMVIEW_CONFIRM_TIMEOUT_MS)
      this->pending_ = false;
    if (now - this->last_received_ >= DREAMVIEW_STATUS_TIMEOUT_MS)
      this->received_ = false;
  }
  bool confirm(const DreamViewStatusAuth &auth, const uint8_t *data, size_t size, uint32_t now) {
    if (!this->pending_ || now - this->requested_at_ >= DREAMVIEW_CONFIRM_TIMEOUT_MS ||
        size != STATUS_PROOF + STATUS_TAG || !auth.verify(data, size, StatusMessage::CONFIRM) ||
        !std::equal(data + 4, data + STATUS_PROOF, this->request_.bytes.begin() + 4))
      return false;
    this->pending_ = false;
    this->key_id_ = auth.key_id();
    this->master_ = this->pending_master_;
    this->confirmed_offer_ = this->pending_offer_;
    this->selected_ = this->pending_selected_;
    this->running_ = this->pending_running_;
    this->assigned_ = this->received_ = true;
    this->last_received_ = now;
    return true;
  }
  bool known(uint32_t now) const {
    return this->received_ && uint32_t(now - this->last_received_) < DREAMVIEW_STATUS_TIMEOUT_MS;
  }
  bool selected(uint32_t) const { return this->selected_; }
  bool running_known(uint32_t now) const { return this->known(now); }
  bool running(uint32_t now) const { return this->known(now) && this->running_; }

 protected:
  FrAddress address_{}, master_{}, pending_master_{};
  std::array<uint8_t, 16> key_id_{};
  DreamViewStatusPacket request_;
  DreamViewOfferSequence pending_offer_{}, confirmed_offer_{};
  uint32_t requested_at_{0}, last_received_{0};
  bool pending_{false}, pending_selected_{false}, pending_running_{false};
  bool address_known_{false}, assigned_{false}, received_{false}, selected_{false}, running_{false};
};

}  // namespace esphome::govee_h6076::protocol
