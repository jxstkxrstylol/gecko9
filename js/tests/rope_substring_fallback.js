// Native Gecko9 limited-memory test: repeated rope-substring OOM fallback.
// Run in a fresh 9front JS shell process with GECKO9_MAX_MEM=32M.
if (typeof isRope !== "function" || typeof gc !== "function") {
  throw new Error("isRope()/gc() are unavailable in this shell");
}

const MiB = 1024 * 1024;
const ROPE_LEN = 64 * MiB;
const ITERATIONS = 24;
let fallbacks = 0;
let nested = 0;

if (isRope("A")) {
  throw new Error("single-character string unexpectedly reported as a rope");
}

const rope = "A".repeat(ROPE_LEN);
if (rope.length !== ROPE_LEN || !isRope(rope)) {
  throw new Error("repeat result is not the expected 64 MiB rope");
}

for (let i = 0; i < ITERATIONS; i++) {
  const start = i + 1;
  const trim = i + 2;
  const expectedLen = ROPE_LEN - start - trim;

  // A 64 MiB rope substring cannot be flattened under the 32 MiB ceiling;
  // the allocation failure must recover into a cheap rope-substring node.
  const sub = rope.slice(start, -trim);
  if (sub.length !== expectedLen) {
    throw new Error(
      "substring length mismatch at iteration " + i + ": " + sub.length
    );
  }
  if (!isRope(sub)) {
    throw new Error("substring fallback did not produce a rope at iteration " + i);
  }
  fallbacks++;

  const inner = sub.slice(1, -1);
  if (inner.length !== expectedLen - 2) {
    throw new Error("nested substring length mismatch at iteration " + i);
  }
  if (!isRope(inner)) {
    throw new Error("nested substring did not stay a rope at iteration " + i);
  }
  nested++;

  // Small substrings must still produce correct characters/values.
  const head = sub.slice(0, 16);
  if (head !== "A".repeat(16)) {
    throw new Error("substring head mismatch at iteration " + i);
  }
  const tail = sub.slice(sub.length - 16);
  if (tail !== "A".repeat(16)) {
    throw new Error("substring tail mismatch at iteration " + i);
  }
  const innerHead = inner.slice(0, 8);
  if (innerHead !== "AAAAAAAA") {
    throw new Error("nested substring head mismatch at iteration " + i);
  }

  if ((i % 4) === 3) {
    gc();
  }
}

// The normal path must still flatten a rope substring into a linear string
// when enough memory is available.
const linearSource = "A".repeat(1024) + "B".repeat(1024);
const linear = linearSource.slice(1, 2047);
if (isRope(linear) || linear.length !== 2046) {
  throw new Error("normal rope substring unexpectedly became a rope");
}
if (linear.charCodeAt(0) !== 65 || linear.charCodeAt(linear.length - 1) !== 66) {
  throw new Error("normal rope substring content mismatch");
}

gc();
print(
  "ROPE_SUBSTRING_FALLBACK_PASS iterations=" +
    ITERATIONS +
    " fallbacks=" +
    fallbacks +
    " nested=" +
    nested
);
