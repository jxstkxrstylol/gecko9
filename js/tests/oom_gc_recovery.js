// Native Gecko9 limited-memory test: repeated catchable OOM and GC recovery.
// Run in a fresh 9front JS shell process with GECKO9_MAX_MEM=64M.
if (typeof gc !== "function") {
  throw new Error("gc() is unavailable in this shell");
}

const MiB = 1024 * 1024;
const HOLD = 32 * MiB;
const REQUEST = 32 * MiB;
const ITERATIONS = 16;
const OOM_PATTERN = /out of memory/i;
let caught = 0;

for (let i = 0; i < ITERATIONS; i++) {
  let hold = new ArrayBuffer(HOLD);
  if (hold.byteLength !== HOLD) {
    throw new Error("hold allocation size mismatch at iteration " + i);
  }
  let view = new Uint8Array(hold);
  view[0] = i & 0xff;
  view[HOLD - 1] = (i + 17) & 0xff;

  // Keep the first 32 MiB live while requesting three more 32 MiB buffers.
  // Under a 64 MiB process ceiling each request must throw a catchable OOM.
  for (let attempt = 0; attempt < 3; attempt++) {
    let blocked;
    try {
      blocked = new ArrayBuffer(REQUEST);
    } catch (e) {
      if (!OOM_PATTERN.test(String(e))) {
        throw new Error(
          "unexpected exception at iteration " + i + " attempt " + attempt + ": " + e
        );
      }
      caught++;
      continue;
    }
    if (blocked) {
      throw new Error(
        "expected out of memory at iteration " + i + " attempt " + attempt
      );
    }
  }

  if (view[0] !== (i & 0xff) || view[HOLD - 1] !== ((i + 17) & 0xff)) {
    throw new Error("live buffer changed after OOM at iteration " + i);
  }

  // Drop every reference to the held buffer (including the typed-array view)
  // so GC can actually release it before the recovery allocation.
  view = null;
  hold = null;
  gc();

  let recovered = new ArrayBuffer(HOLD);
  if (recovered.byteLength !== HOLD) {
    throw new Error("recovery allocation size mismatch at iteration " + i);
  }
  let recoveredView = new Uint8Array(recovered);
  recoveredView[0] = i & 0xff;
  recoveredView[HOLD - 1] = (i + 53) & 0xff;
  if (
    recoveredView[0] !== (i & 0xff) ||
    recoveredView[HOLD - 1] !== ((i + 53) & 0xff)
  ) {
    throw new Error("recovered buffer check failed at iteration " + i);
  }

  // A small JS-heap allocation must also succeed after each recovered OOM.
  const marker = "ok:" + i;
  if (marker.length !== 3 + i.toString().length) {
    throw new Error("post-recovery string check failed at iteration " + i);
  }

  recoveredView = null;
  recovered = null;
  if ((i & 3) === 3) {
    gc();
  }
}

gc();
print(
  "OOM_GC_RECOVERY_PASS iterations=" +
    ITERATIONS +
    " caught=" +
    caught
);
