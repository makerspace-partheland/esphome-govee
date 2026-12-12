#include "../components/govee_h6076/protocol.h"
#include "../components/govee_h6076/dreamview_status.h"

#include <cassert>
#include <iostream>

using namespace esphome::govee_h6076::protocol;

int main() {
  // Synthetic addresses. The UART reply stores the bytes in reverse order.
  const std::array<uint8_t, 20> reply{0xAA, 7, 6, 0x10, 0x44, 0x33, 0x22, 0x11, 0x02, 0,
                                      0,    0, 0, 0,    0,    0,    0,    0,    0,    0xFD};
  const FrAddress own{0x02, 0x11, 0x22, 0x33, 0x44, 0x10};
  const FrAddress master{0x02, 0x11, 0x22, 0x33, 0x44, 0x20};
  const FrAddress other{0x02, 0x11, 0x22, 0x33, 0x44, 0x30};
  FrAddress address{};
  assert(decode_fr_address(reply.data(), reply.size(), address) && address == own);
  auto bad = reply;
  bad[8] ^= 1;
  assert(!decode_fr_address(bad.data(), bad.size(), address) && address == own);
  assert(!decode_fr_address(reply.data(), 19, address));

  // RFC 4231 test case 1. The trailing zeros in our fixed-size key are
  // equivalent to the HMAC block padding of the 20-byte RFC key.
  DreamViewStatusAuth reference_auth;
  DreamViewStatusKey reference_key{};
  std::fill_n(reference_key.begin(), 20, 0x0B);
  reference_auth.set_key(reference_key);
  DreamViewStatusPacket reference_packet;
  reference_packet.bytes = {'H', 'i', ' ', 'T', 'h', 'e', 'r', 'e'};
  const std::array<uint8_t, 32> reference_tag{0xB0, 0x34, 0x4C, 0x61, 0xD8, 0xDB, 0x38, 0x53, 0x5C, 0xA8, 0xAF,
                                              0xCE, 0xAF, 0x0B, 0xF1, 0x2B, 0x88, 0x1D, 0xC2, 0x00, 0xC9, 0x83,
                                              0x3D, 0xA7, 0x26, 0xE9, 0x37, 0x6C, 0x2E, 0x32, 0xCF, 0xF7};
  assert(reference_auth.sign(reference_packet, 8));
  assert(std::equal(reference_tag.begin(), reference_tag.end(), reference_packet.bytes.begin() + 8));

  DreamViewStatusAuth auth, wrong_key, unconfigured;
  auth.set_key({1});  // Synthetic test keys only.
  wrong_key.set_key({2});
  DreamViewStatusMaster sender;
  StatusMembers members{own, other};
  uint8_t generation = 0;
  auto nonce = [&](DreamViewNonce &out) {
    out = {++generation};
    return true;
  };
  auto offer = [&](uint8_t flags, uint32_t now) {
    return sender.offer(auth, master, {++generation}, flags, members, 2, now);
  };
  const auto first = offer(7, 100);
  // Independent HMAC-SHA256 vector over the complete, encoded offer.
  const std::array<uint8_t, 32> expected_tag{0xBE, 0x59, 0xE7, 0x13, 0x40, 0x8A, 0x43, 0x38, 0xA6, 0x46, 0xF4,
                                             0xD2, 0x9F, 0xD1, 0xD9, 0x42, 0xB2, 0x5B, 0xBA, 0x8C, 0x06, 0x27,
                                             0xA5, 0x1D, 0xE9, 0x26, 0x3A, 0xF9, 0x49, 0xC9, 0x53, 0x3B};
  assert(first.size == 72 && std::equal(expected_tag.begin(), expected_tag.end(), first.bytes.begin() + 40));
  DreamViewParticipant participant, second;
  const auto request = [&](DreamViewParticipant &target, const DreamViewStatusPacket &msg, uint32_t now) {
    return target.request(auth, msg.bytes.data(), msg.size, now, nonce);
  };
  assert(!request(participant, first, 100).size);
  participant.set_address(own);
  second.set_address(other);
  assert(!participant.request(wrong_key, first.bytes.data(), first.size, 100, nonce).size);
  auto modified = first;
  modified.bytes[STATUS_PREFIX] ^= 2;
  assert(!request(participant, modified, 100).size);
  for (uint8_t version : {1, 2, 3}) {
    modified = first;
    modified.bytes[3] = version;
    assert(!request(participant, modified, 100).size);
  }
  assert(!sender.offer(unconfigured, master, {42}, 7, members, 2, 101).size);
  const auto exchange = [&](DreamViewParticipant &target, const DreamViewStatusPacket &msg, uint32_t now) {
    const auto query = request(target, msg, now);
    assert(query.size != 0);
    assert(!sender.answer(wrong_key, query.bytes.data(), query.size, now).size);
    auto invalid_query = query;
    invalid_query.bytes[STATUS_PREFIX + 6] ^= 1;
    assert(!sender.answer(auth, invalid_query.bytes.data(), invalid_query.size, now).size);
    const auto reply = sender.answer(auth, query.bytes.data(), query.size, now);
    assert(reply.size != 0);
    assert(!sender.answer(auth, query.bytes.data(), query.size, now).size);
    auto invalid_reply = reply;
    invalid_reply.bytes[reply.size - 1] ^= 1;
    assert(!target.confirm(auth, invalid_reply.bytes.data(), invalid_reply.size, now));
    assert(!target.confirm(wrong_key, reply.bytes.data(), reply.size, now));
    assert(target.confirm(auth, reply.bytes.data(), reply.size, now));
    assert(!target.confirm(auth, reply.bytes.data(), reply.size, now));
    return reply;
  };
  const auto active = offer(3, 102);
  const auto old_reply = exchange(participant, active, 102);
  exchange(second, active, 102);
  assert(participant.selected(102) && participant.running(102));
  assert(second.selected(102) && second.running_known(102) && !second.running(102));
  assert(!request(participant, active, 103).size);  // Fresh, unchanged report.
  const auto partial = offer(5, 104);
  exchange(participant, partial, 104);
  exchange(second, partial, 104);
  assert(participant.selected(104) && !participant.running(104));
  assert(second.running(104));
  const auto unrelated = sender.offer(auth, other, {++generation}, 0, members, 2, 105);
  assert(!request(participant, unrelated, 105).size);

  // A delayed confirmation for an earlier release must not undo a newer
  // authenticated offer that supersedes it during the same boot.
  DreamViewNonce release_sequence{22};
  release_sequence[8] = 1;
  const auto release_offer = sender.offer(auth, master, release_sequence, 0, members, 2, 105);
  const auto release_query = request(participant, release_offer, 105);
  const auto release_proof = sender.answer(auth, release_query.bytes.data(), release_query.size, 105);
  assert(release_proof.size);
  release_sequence[8]++;
  const auto still_selected = sender.offer(auth, master, release_sequence, 5, members, 2, 106);
  assert(!request(participant, still_selected, 106).size);  // No changes to confirm.
  assert(!participant.confirm(auth, release_proof.bytes.data(), release_proof.size, 106));
  assert(participant.selected(106));

  auto stored = participant.stored();
  DreamViewParticipant rebooted;
  rebooted.set_address(own);
  assert(!rebooted.restore(stored, wrong_key));  // Key rotation discards the old binding.
  stored.version = 1;
  assert(!rebooted.restore(stored, auth));  // Unsigned pre-upgrade record.
  assert(rebooted.restore(participant.stored(), auth));
  assert(rebooted.selected(106) && !rebooted.running_known(106));
  assert(!second.restore(participant.stored(), auth));
  assert(!rebooted.confirm(auth, old_reply.bytes.data(), old_reply.size, 106));
  const auto stale_query = request(rebooted, active, 106);  // Old offer cannot establish freshness.
  assert(stale_query.size && !sender.answer(auth, stale_query.bytes.data(), stale_query.size, 106).size);
  assert(!rebooted.confirm(auth, old_reply.bytes.data(), old_reply.size, 106));

  const uint32_t before_wrap = UINT32_MAX - 10;
  auto current = offer(1, before_wrap);
  auto late_query = request(rebooted, current, before_wrap);
  const auto late_reply = sender.answer(auth, late_query.bytes.data(), late_query.size, before_wrap);
  assert(late_reply.size && !rebooted.confirm(auth, late_reply.bytes.data(), late_reply.size, 4000));
  rebooted.expire(4000);
  assert(!rebooted.confirm(auth, late_reply.bytes.data(), late_reply.size, before_wrap));
  DreamViewStatusMaster restarted;
  assert(!restarted.answer(auth, late_query.bytes.data(), late_query.size, 0).size);
  restarted.offer(auth, master, {++generation}, 1, members, 2, 0);
  assert(!restarted.answer(auth, late_query.bytes.data(), late_query.size, 1).size);
  assert(!sender.answer(auth, late_query.bytes.data(), late_query.size, 6000).size);
  assert(rebooted.selected(6000));
  // Confirm a current master's explicit release, including removal from the roster.
  members[0] = other;
  current = offer(1, 6001);
  exchange(rebooted, current, 6001);
  assert(!rebooted.selected(6001) && rebooted.running_known(6001));
  members[0] = own;
  const auto foreign_idle = sender.offer(auth, other, {++generation}, 0, members, 1, 6001);
  assert(!request(rebooted, foreign_idle, 6001).size && rebooted.stored().master == master);
  const auto handover = sender.offer(auth, other, {++generation}, 3, members, 1, 6002);
  exchange(rebooted, handover, 6002);
  assert(rebooted.stored().master == other);
  assert(rebooted.running(6002));
  rebooted.expire(6002 + DREAMVIEW_STATUS_TIMEOUT_MS);
  assert(rebooted.selected(6002) && !rebooted.running_known(6002));

  Controller controller;
  controller.begin(0);
  const uint8_t status[]{0, 0, 1, 93, 0, 0, 0, 0, 191, 79, 43, 0, 0};
  controller.receive(0xC1, status, sizeof(status), 0);
  controller.set_participant_locked(true);
  State target = controller.state();
  target.power = false;
  target.red = 0;
  controller.request(target);
  controller.start_music(99, 4);
  controller.start_scene(2);
  controller.start_segments({});
  assert(!controller.start_sleep({}));
  assert(!controller.effect_requested());
  controller.tick(5000, [](const Packet &packet) { assert(packet.bytes[6] == 0x82); });
  controller.set_participant_locked(false);
  controller.request(target);
  bool switched_off = false;
  controller.tick(5001, [&](const Packet &packet) { switched_off = packet.bytes[6] == 0x86 && packet.bytes[7] == 0; });
  assert(switched_off);
  std::cout << "Authenticated DreamView exchanges, rejection, reboot, expiry and control locks passed\n";
}
