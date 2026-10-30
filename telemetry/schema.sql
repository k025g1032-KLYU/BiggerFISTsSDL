CREATE TABLE IF NOT EXISTS play_events (
    event_id TEXT PRIMARY KEY,
    install_id TEXT NOT NULL,
    session_id TEXT NOT NULL,
    build_id TEXT NOT NULL,
    tick INTEGER NOT NULL,
    event_type TEXT NOT NULL,
    data_json TEXT NOT NULL,
    received_at TEXT NOT NULL DEFAULT (datetime('now'))
);
CREATE INDEX IF NOT EXISTS play_events_build_type
    ON play_events(build_id, event_type, received_at);
CREATE INDEX IF NOT EXISTS play_events_session
    ON play_events(session_id, tick);
