const EVENT_TYPES = new Set([
  "session_start", "session_heartbeat", "session_end", "phase_enter",
  "phase_exit", "phase_skip", "tutorial_step_start", "tutorial_step_end",
  "tutorial_reminder", "practice_end", "battle_start", "wave_start",
  "wave_end", "battle_end", "battle_retry", "battle_summary",
  "boss_move_start", "boss_move_release", "boss_move_hit", "shield_broken",
  "gamepad_used",
]);

const FIELD_NAMES = new Set([
  "phase", "next_phase", "reason", "step", "duration_ticks", "wave",
  "wave_count", "result", "player_hp", "shield_layers", "generator_hp",
  "base_hp", "boss_hp", "left_hit", "right_hit", "reminders",
  "punch_left", "punch_right", "rocket_left", "rocket_right",
  "punch_hits", "rocket_hits", "ultimate_hits", "ultimate_uses",
  "dodge_uses", "charge_cancels", "shield_hits", "health_hits",
  "projectile_hits", "charge_hits", "burst_hits", "other_hits",
  "move", "trigger", "distance_bucket", "hit", "config_hash",
  "practice_ticks", "attempt", "skipped", "mode",
]);

const IDENTIFIER = /^[0-9a-f]{32}$/;
const BUILD_ID = /^[a-zA-Z0-9._-]{1,64}$/;
const FIELD_NAME = /^[a-z][a-z0-9_]{0,39}$/;
const BATTLE_FIELDS = ["phase", "wave", "wave_count", "player_hp",
  "shield_layers", "generator_hp", "base_hp", "attempt", "config_hash"];
const EVENT_FIELDS = {
  session_start: [], session_heartbeat: ["phase"], session_end: ["phase"],
  gamepad_used: [],
  phase_enter: ["phase"],
  phase_exit: ["phase", "next_phase", "duration_ticks", "reason"],
  phase_skip: ["phase", "step"],
  tutorial_step_start: ["step"],
  tutorial_step_end: ["step", "duration_ticks", "left_hit", "right_hit",
    "reminders", "skipped"],
  tutorial_reminder: ["step"], practice_end: ["practice_ticks", "reason"],
  battle_start: BATTLE_FIELDS, battle_retry: BATTLE_FIELDS,
  battle_end: [...BATTLE_FIELDS, "result", "duration_ticks", "reason"],
  battle_summary: ["phase", "attempt", "config_hash", "punch_left",
    "punch_right", "rocket_left", "rocket_right", "punch_hits",
    "rocket_hits", "ultimate_hits", "ultimate_uses", "dodge_uses",
    "charge_cancels", "shield_hits", "health_hits", "projectile_hits",
    "charge_hits", "burst_hits", "other_hits"],
  wave_start: ["phase", "wave"],
  wave_end: ["phase", "wave", "duration_ticks"],
  boss_move_start: ["move", "trigger", "distance_bucket"],
  boss_move_release: ["move", "duration_ticks", "distance_bucket"],
  boss_move_hit: ["move", "distance_bucket"],
  shield_broken: BATTLE_FIELDS,
};

function validEvent(event) {
  if (!event || typeof event !== "object" || Array.isArray(event)) return false;
  if (event.schema_version !== 1 || !IDENTIFIER.test(event.event_id) ||
      !IDENTIFIER.test(event.install_id) || !IDENTIFIER.test(event.session_id) ||
      !BUILD_ID.test(event.build_id) || !EVENT_TYPES.has(event.type) ||
      !Number.isSafeInteger(event.tick) || event.tick < 0 || event.tick > 2 ** 40)
    return false;
  if (!event.data || typeof event.data !== "object" || Array.isArray(event.data))
    return false;
  const entries = Object.entries(event.data);
  if (entries.length > 30) return false;
  const required = {
    phase_enter: ["phase"], phase_exit: ["phase", "duration_ticks"],
    tutorial_step_start: ["step"],
    tutorial_step_end: ["step", "duration_ticks", "reminders"],
    battle_start: ["phase", "attempt", "config_hash"],
    battle_end: ["phase", "result", "duration_ticks", "config_hash"],
    battle_summary: ["phase", "attempt", "config_hash"],
    boss_move_start: ["move", "trigger", "distance_bucket"],
    boss_move_release: ["move", "duration_ticks", "distance_bucket"],
    boss_move_hit: ["move", "distance_bucket"],
  }[event.type] || [];
  if (required.some(key => !(key in event.data))) return false;
  return entries.every(([key, value]) =>
    FIELD_NAME.test(key) && FIELD_NAMES.has(key) &&
    EVENT_FIELDS[event.type].includes(key) &&
    ((typeof value === "string" && value.length <= 128 &&
      !/[\r\n\u0000-\u001f]/.test(value)) ||
     (typeof value === "number" && Number.isFinite(value) &&
      Math.abs(value) <= 1e9) || typeof value === "boolean"));
}

export default {
  async fetch(request, env) {
    const path = new URL(request.url).pathname;
    if (path !== "/v1/events") return new Response("Not found", { status: 404 });
    if (request.method !== "POST") return new Response("Method not allowed", { status: 405 });
    if (!request.headers.get("content-type")?.startsWith("application/json"))
      return new Response("JSON required", { status: 415 });
    const size = Number(request.headers.get("content-length"));
    if (Number.isFinite(size) && size > 65536)
      return new Response("Too large", { status: 413 });
    const reader = request.body?.getReader();
    if (!reader) return new Response("Invalid JSON", { status: 400 });
    const chunks = [];
    let totalBytes = 0;
    while (true) {
      const { done, value } = await reader.read();
      if (done) break;
      totalBytes += value.byteLength;
      if (totalBytes > 65536) {
        await reader.cancel();
        return new Response("Too large", { status: 413 });
      }
      chunks.push(value);
    }
    const bytes = new Uint8Array(totalBytes);
    let offset = 0;
    for (const chunk of chunks) {
      bytes.set(chunk, offset);
      offset += chunk.byteLength;
    }
    let raw;
    try { raw = new TextDecoder("utf-8", { fatal: true }).decode(bytes); }
    catch { return new Response("Invalid UTF-8", { status: 400 }); }
    let batch;
    try { batch = JSON.parse(raw); } catch {
      return new Response("Invalid JSON", { status: 400 });
    }
    if (!batch || !Array.isArray(batch.events) || batch.events.length < 1 ||
        batch.events.length > 50 || !batch.events.every(validEvent))
      return new Response("Invalid events", { status: 400 });
    const installId = batch.events[0].install_id;
    if (batch.events.some(event => event.install_id !== installId))
      return new Response("Mixed installations", { status: 400 });
    if (env.RATE_LIMITER) {
      const clientIp = request.headers.get("cf-connecting-ip");
      if (clientIp) {
        const { success } = await env.RATE_LIMITER.limit({ key: `ip:${clientIp}` });
        if (!success) return new Response("Rate limited", { status: 429 });
      }
      const { success } = await env.RATE_LIMITER.limit({ key: `install:${installId}` });
      if (!success) return new Response("Rate limited", { status: 429 });
    }
    const statements = batch.events.map(event => env.DB.prepare(
      "INSERT OR IGNORE INTO play_events " +
      "(event_id, install_id, session_id, build_id, tick, event_type, data_json) " +
      "VALUES (?, ?, ?, ?, ?, ?, ?)"
    ).bind(event.event_id, event.install_id, event.session_id,
      event.build_id, event.tick, event.type, JSON.stringify(event.data)));
    await env.DB.batch(statements);
    return new Response(null, { status: 204 });
  },

  async scheduled(_event, env) {
    await env.DB.prepare("DELETE FROM play_events WHERE received_at < datetime('now', '-90 days')").run();
  },
};

export { validEvent };
