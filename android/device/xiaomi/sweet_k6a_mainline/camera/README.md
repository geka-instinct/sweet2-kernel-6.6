# Camera translator (HAL), piece by piece

Built piece by piece and host-tested before any Android tree
exists to link it into. Each piece must connect to the previous
one in a test, and no piece may fake success.

## Piece 1 (done, host-tested 24/24)

`CameraHal.h/.cpp`, Android-free core modelled on the measured
stock interface `android.hardware.camera.provider@2.4`:

- Provider enumerates the five measured cameras (slot order,
  sensor, CSIPHY, measured RAW10 mode tables).
- Exclusive device open; unknown id and double open refused.
- Stream configure accepts exact measured modes only.
- Start/stop state machine with explicit bad-state refusals.
- `requestCapture()` always `kNotImplemented`: no fabricated
  frame, ever.
- `Backend` is the seam to the kernel. `StubBackend` refuses
  everything (no sensor has streamed on the modern kernel);
  host tests inject a mock and verify call order, failure
  propagation, and that failed operations leave honest state.

Run: `g++ -std=c++17 -Wall -Wextra -Werror CameraHal.cpp
host_test.cpp -o /tmp/camera-host-test && /tmp/camera-host-test`

## Next pieces, in order

2. Real V4L2 backend behind the same seam: open CAMSS video
   node, set format from mode, queue buffers. Host-testable
   against a fake fd layer; device proof needs kernel boot.
3. Frame delivery: dequeue, timestamp, hand buffer up.
   Capture stops refusing only here, with a real buffer.
4. Metadata: exposure/gain/focus/flash controls mapped to
   sensor driver controls.
5. HIDL 2.4 service wrapper + manifest/sepolicy/rc enable.
   This piece needs the Android tree (RAM wall on this
   workstation) or a sibling build environment; pieces 1-4
   do not.

Nothing here is built into an image, installed, or pushed.
