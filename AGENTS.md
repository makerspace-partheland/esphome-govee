# Commit messages

Write commit titles and descriptions in English for this project.

# Instruction language

Maintain this project's `AGENTS.md` in English.

# Branches and version tags

- `main` contains the current stable code. Tested releases receive fixed Git tags using `release-YYYYMMDD`, for example `release-20261031`.
- `dev` is the development branch. Selected test versions from this branch receive fixed tags using `dev-YYYYMMDD`, for example `dev-20261031`.
- For additional releases of the same type on the same day, append `.1`, `.2`, and so on, for example `release-20261031.1` or `dev-20261031.1`.
- Do not move or reuse published tags. Assign a new tag to corrections.
- For a tagged revision, `VERSION` in `components/govee_h6076/__init__.py` must match the tag.
- Device templates continue to use `ref: main`, so regular firmware rebuilds use the current stable code, subject to ESPHome's cache refresh interval. A fixed release or development tag selects a specific revision; `ref: dev` follows the development branch.
- This convention alone does not authorize creating branches or tags, committing, pushing, or publishing.

# Setting up a lamp in Home Assistant

When a user has a lamp in front of them, guide them from identification to a working Home Assistant device. Run the steps covered by the user's authorization when you have access. Give the user one concrete action at a time for the steps that need their hands.

1. **Identify the lamp and its current setup.** Find the model in the [project README](README.md) and check whether it already runs ESPHome or has an entry in the target Home Assistant instance. For a first installation, match the board revision and chip against the photos and markings in the flashing guide for [H6022](examples/h6022/flashing.md), [H6056](examples/h6056/flashing.md), or [H6076](examples/h6076/flashing.md). Resolve any mismatch before wiring.
2. **Prepare the device configuration.** Follow the model's configuration guide for [H6022](examples/h6022/README.md), [H6056](examples/h6056/README.md), or [H6076](examples/h6076/README.md) and use its linked YAML in the user's language. Keep the per-device YAML and its secrets in the user's ESPHome configuration directory. If credentials are missing, have the user enter them directly in that environment. For an existing ESPHome device, preserve its working configuration and node name.
3. **Ask about optional features.** Before building, ask whether to use the standard effects or import the model's external scene catalogue. Treat unverified redistribution rights as absent and keep the catalogue data out of the repository. Explain this to the user and point to the pinned source used by the optional build import in [UPSTREAM.md](UPSTREAM.md). Enable `external_scenes` in the device YAML only after the user opts in. For supported [DreamView](examples/dreamview/README.md) and Bluetooth proxy options, explain the template defaults, ask separately and apply the user's choices.
4. **Validate and build.** Use the ESPHome version, component source and build instructions in the selected guide and YAML. Confirm that the build succeeded before starting the upload. For an unpublished revision, use the [local component](components/govee_h6076/) from the builder's checkout in the per-device configuration.
5. **Install the firmware.** For a first installation, follow the selected flashing guide for tools, wiring, boot mode, upload and safe reassembly. Match the host's serial port to the adapter before writing. For a reachable ESPHome device, use the guide's OTA path if a firmware update is needed. Diagnose a failed step from the guide and current output before asking for a physical check.
6. **Add the lamp and check it in use.** Once the lamp boots normally and joins Wi-Fi, add or confirm the entry using the ESPHome integration linked in the flashing guide. Check that the device and expected entities are available, then use the model's Home Assistant controls section and the flashing guide's acceptance checks to verify that commands change the physical lamp and that the reported state agrees. Use live evidence when available and ask the user to confirm the visible result when needed.

# DreamView live audio tests

- Use a short excerpt of actual music for authorized playback. Do not use synthetic beeps, pulse trains, or test tones.
- Start quietly and raise the volume gradually until the lamps visibly respond to the music. Use the lowest volume that produces that response.
- Before treating a lack of light response as a test result, confirm that the same music at the same volume produces a visible response in a state where the lamps are expected to react.

# Adding a local animation

- Choose a reference independently for each model and study it on that lamp. A linear strip can show a handoff between adjacent emitters, while a cylindrical diffuser can blend the same pattern into a stationary wash. Follow one light feature from its first appearance through its decay and through a turn or loop if it travels. Where a public scene description exists, check which layers provide the background and accents, which areas they occupy, and which movement controls are enabled.
- Describe the intended appearance before encoding it: which lights stay on, how a feature enters the neighbouring LEDs, how its leading and trailing edges differ, and when the next event begins. Choose original geometry, colours and timing. For a table lamp, distinguish movement around the circumference from movement along its height. Keep the profile available with the optional catalogue disabled.
- For a locally rendered H6076 effect, compute the seven RGB values from elapsed time. Let adjacent segments share the light as a feature passes between them. Register the callback in `H6076_LOCAL_RENDERERS` in `light.py` and enable `render_locally` in both H6076 templates. The existing UART scheduler sends up to two changed segment colours per acknowledged packet. Keep frame generation independent of acknowledgement timing. For a native scene, encode the sequence for the lamp controller. The H6022 and H6076 use different scene formats. In the model's `h6022_animations.py` or `h6076_animations.py`, implement `animation_parameter(profile_name)` for the scene body and `animation_selector(profile_name)` for the device scene ID. Use a selector that the device accepts and check for collisions with direct scenes and the optional catalogue. Preserve the existing YAML profile names.
- Use an English display name that describes the visible motion on that model. Keep the profile key and scene ID stable when renaming an effect. Register the profile in `ANIMATION_NAMES` in `light.py`. List it under `native_program.animations` in the H6022 template and add a `govee_animation` main light effect to both H6076 templates. Check scene selection, acknowledgement, model-specific status feedback, dimming, power-off and DreamView locks. Build the examples with the optional catalogue both enabled and disabled.
- Compare the reference and the new effect at the same master brightness on the same lamp. Look at individual emitters and the pattern across them. For a reported jump, compare the rejected and revised effect at the same settings: inspect the unsmoothed rise and decay at the core and its neighbours, including any pauses, clipping and loop boundaries. Camera frame rate and controller acknowledgements alone do not measure visible smoothness.
