# Play data receiver

The game sends only the event types and fields accepted by `worker.js`. The
Worker writes them to D1. There is no public report route or admin key in the
game. The project owner runs report queries through Wrangler after logging in
to Cloudflare. `event_id` is the D1 primary key, so retries are idempotent.

## Set up

1. Install Node.js and use `npx wrangler login` with the owner's Cloudflare
   account. No runtime Node dependency is added to the game.
2. Run `npx wrangler d1 create biggerfists-play-data` in this directory. Put
   the returned database ID into `wrangler.toml`.
3. Run `npx wrangler d1 execute biggerfists-play-data --remote --file schema.sql`.
4. Run `npm test`, then `npx wrangler deploy`. Record the resulting HTTPS URL.
5. Put `endpoint https://YOUR-WORKER.workers.dev/v1/events` in the game's
   `config/telemetry.cfg`, rebuild the Release package, and test with a small
   group before publishing. A commented or missing endpoint disables collection.
6. Use the SELECT statements in `reports.sql` with `--command` to display
   aggregate tables. `--file reports.sql` only confirms that all queries run;
   it prints execution totals rather than the result rows. Use the Cloudflare
   dashboard or authenticated Wrangler export for raw data. There is
   deliberately no public query endpoint.

The Worker accepts up to 50 events and 64 KiB per request, allows only known
fields, rate limits requests, and deletes raw events after 90 days with its
daily scheduled trigger. Keep the D1 binding and trigger enabled. Before
publishing, state the endpoint, data categories, opt-out control, and 90-day
retention on the itch.io game page. The first game launch shows the notice on
Title; F10 or gamepad View changes the choice there. Turning collection off
deletes locally queued events and the local install ID. A request already in
flight can finish before the off setting takes effect.

The game only collects in a configured Release full-game launch. Debug,
previews, smoke tests, and replay runs do not construct the telemetry client.
The `gamepad_used` event is sent once per session after meaningful gamepad
movement, aiming, attack, dodge, or view control during gameplay. Merely
connecting a controller or using Start/View on Title does not count. It shows
whether a gamepad was used at least once, not the player's primary device.
If the network is unavailable, the game continues and retries a bounded local
queue on a later run. Report queries must group by `build_id` and
`config_hash` when comparing encounter balance. `session_end` denotes a
normal exit; absence of it is not proof of a crash.
