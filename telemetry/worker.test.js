import test from "node:test";
import assert from "node:assert/strict";
import worker, { validEvent } from "./worker.js";

const id = "0123456789abcdef0123456789abcdef";
const sample = { schema_version: 1, event_id: id, install_id: id,
  session_id: id, build_id: "test-build", tick: 60,
  type: "phase_enter", data: { phase: "Day1" } };

test("validates known event fields and rejects extra personal data", () => {
  assert.equal(validEvent(sample), true);
  assert.equal(validEvent({ ...sample, type: "unknown" }), false);
  assert.equal(validEvent({ ...sample, data: { email: "someone@example.com" } }), false);
  assert.equal(validEvent({ ...sample, data: { phase: "Day1", move: "Boxer" } }), false);
  assert.equal(validEvent({ ...sample, type: "gamepad_used", data: {} }), true);
  assert.equal(validEvent({ ...sample, type: "gamepad_used",
    data: { gamepad_name: "Controller" } }), false);
});

test("accepts a batch and retries without duplicate rows", async () => {
  const ids = new Set();
  const env = { DB: {
    prepare() { return { bind(...values) { return values; } }; },
    async batch(statements) { for (const statement of statements) ids.add(statement[0]); }
  }, RATE_LIMITER: { async limit() { return { success: true }; } } };
  const request = () => new Request("https://example.test/v1/events", {
    method: "POST", headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ events: [sample] })
  });
  assert.equal((await worker.fetch(request(), env)).status, 204);
  assert.equal((await worker.fetch(request(), env)).status, 204);
  assert.equal(ids.size, 1);
});

test("rejects oversized batches, mixed installs and unknown fields", async () => {
  const env = { DB: { prepare() { throw Error("should not write"); } } };
  const post = events => new Request("https://example.test/v1/events", {
    method: "POST", headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ events })
  });
  assert.equal((await worker.fetch(post(Array(51).fill(sample)), env)).status, 400);
  assert.equal((await worker.fetch(post([{ ...sample, data: { name: "x" } }]), env)).status, 400);
  assert.equal((await worker.fetch(post([sample, { ...sample, install_id: "f".repeat(32) }]), env)).status, 400);
  assert.equal((await worker.fetch(post([{ ...sample, type: "battle_end" }]), env)).status, 400);
  const oversized = { ...sample, data: { phase: "Day1", reason: "x".repeat(66000) } };
  assert.equal((await worker.fetch(post([oversized]), env)).status, 413);
});

test("rate limits before writing and removes expired events", async () => {
  let writes = 0;
  const env = {
    DB: { prepare() { ++writes; return { run: async () => {} }; } },
    RATE_LIMITER: { async limit() { return { success: false }; } },
  };
  const response = await worker.fetch(new Request("https://example.test/v1/events", {
    method: "POST", headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ events: [sample] }),
  }), env);
  assert.equal(response.status, 429);
  assert.equal(writes, 0);
  await worker.scheduled({}, env);
  assert.equal(writes, 1);
});
