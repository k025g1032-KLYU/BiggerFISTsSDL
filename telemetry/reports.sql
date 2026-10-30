-- Run with: npx wrangler d1 execute biggerfists-play-data --remote --file reports.sql
-- Compare one build at a time; different encounter configurations have distinct config_hash values.

-- Sessions reaching each full-game phase.
SELECT build_id, json_extract(data_json, '$.phase') AS phase,
       COUNT(DISTINCT session_id) AS sessions
FROM play_events
WHERE event_type = 'phase_enter'
GROUP BY build_id, phase
ORDER BY build_id, phase;

-- A session is counted once after meaningful gameplay input from a gamepad.
SELECT build_id,
       COUNT(DISTINCT CASE WHEN event_type = 'session_start'
           THEN session_id END) AS sessions,
       COUNT(DISTINCT CASE WHEN event_type = 'gamepad_used'
           THEN session_id END) AS gamepad_used_sessions
FROM play_events
WHERE event_type IN ('session_start', 'gamepad_used')
GROUP BY build_id
ORDER BY build_id;

-- Last observed phase when no normal session_end was received. This can mean
-- an abrupt exit, offline upload, or a missing event; it is not a crash count.
WITH ranked AS (
    SELECT build_id, session_id,
           json_extract(data_json, '$.phase') AS phase,
           ROW_NUMBER() OVER (PARTITION BY build_id, session_id
               ORDER BY tick DESC) AS position
    FROM play_events WHERE event_type = 'phase_enter'
), normal_exits AS (
    SELECT DISTINCT session_id FROM play_events WHERE event_type = 'session_end'
)
SELECT ranked.build_id, ranked.phase, COUNT(*) AS last_seen_sessions
FROM ranked LEFT JOIN normal_exits ON ranked.session_id = normal_exits.session_id
WHERE ranked.position = 1 AND normal_exits.session_id IS NULL
GROUP BY ranked.build_id, ranked.phase
ORDER BY ranked.build_id, ranked.phase;

-- Tutorial completion, reminders and median-like average duration (seconds).
SELECT build_id, json_extract(data_json, '$.step') AS step,
       COUNT(*) AS completed_or_skipped,
       ROUND(AVG(json_extract(data_json, '$.duration_ticks')) / 60.0, 1) AS average_seconds,
       ROUND(AVG(json_extract(data_json, '$.reminders')), 2) AS average_reminders,
       SUM(json_extract(data_json, '$.skipped') = 1) AS skipped
FROM play_events
WHERE event_type = 'tutorial_step_end'
GROUP BY build_id, step
ORDER BY build_id, step;

-- Failure by battle and wave; config_hash separates edited encounter files.
SELECT build_id, json_extract(data_json, '$.config_hash') AS config_hash,
       json_extract(data_json, '$.phase') AS phase,
       json_extract(data_json, '$.wave') AS wave,
       COUNT(*) AS attempts,
       SUM(json_extract(data_json, '$.result') = 'game_over') AS game_overs,
       ROUND(100.0 * SUM(json_extract(data_json, '$.result') = 'game_over') /
           COUNT(*), 1) AS game_over_percent
FROM play_events
WHERE event_type = 'battle_end'
GROUP BY build_id, config_hash, phase, wave
ORDER BY build_id, config_hash, phase, wave;

-- Direct Boss attack contacts compared with releases. Crystal projectile contact
-- is not yet attributed to its launch and is excluded from this rate.
SELECT build_id, json_extract(data_json, '$.move') AS move,
       SUM(event_type = 'boss_move_release') AS releases,
       SUM(event_type = 'boss_move_hit') AS contacts,
       ROUND(100.0 * SUM(event_type = 'boss_move_hit') /
           NULLIF(SUM(event_type = 'boss_move_release'), 0), 1) AS contact_percent
FROM play_events
WHERE event_type IN ('boss_move_release', 'boss_move_hit')
  AND json_extract(data_json, '$.move') NOT IN ('CrystalSpike', 'CrystalCube')
GROUP BY build_id, move
ORDER BY build_id, move;

-- Spread Burst triggers, warning time and release distance.
SELECT build_id, json_extract(data_json, '$.trigger') AS trigger,
       COUNT(*) AS activations
FROM play_events
WHERE event_type = 'boss_move_start'
  AND json_extract(data_json, '$.move') = 'SpreadBurst'
GROUP BY build_id, trigger;
