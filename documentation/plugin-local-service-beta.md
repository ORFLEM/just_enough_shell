# Local service broker (Plugin API 1.3.0-beta.2)

This is an experimental, optional transport for sandboxed Facet plugins with an
isolated backend. It does not grant sockets or general access to localhost.
The non-streaming `model.chat` capability retains its separate API.

1. The public `manifest.json` declares
   `"api_request": ["service.local"]` and `"local_services": ["demo"]`.
2. The owner chooses each operation's exact route in the plugin's **local**
   registration, under its approved UUID. For a test service:

   ```toml
   [plugin.example]
   uuid = "2395eb24-50b1-438b-be64-ba983391069b"
   active = true

   [plugin.example.mvp_services.demo]
   address = "127.0.0.1"
   port = 8377
   method = "POST"
   path = "/events"
   ```

3. After a click or submit, the plugin backend can propose exactly one
   `{"state":{},"service_request":{"operation":"demo","body":{"text":"hello"}}}`
   in its ordinary response. The backend sees only operation names in
   `capabilities.local_services`; it cannot select a destination, add HTTP
   headers, or run requests at init, on hover, or from stream messages.
   Network failures do not quarantine the plugin.
4. The service replies with HTTP 200 and `Content-Type: application/x-ndjson`.
   Every newline-terminated record must be a bounded JSON object. The view and
   the next backend action see `service.status`, `service.operation`, and the
   ordered `service.events` array. The host refreshes the UI during the
   request. Statuses: `idle`, `running`, `done`, `error`, `busy`, `canceled`.
5. A button can call `actions.call("service.cancel", null)`. Closing or
   leaving the view also aborts its transfer. This closes the HTTP connection;
   it cannot guarantee the server itself stops work.

One request per view and at most four globally; maximum 60 seconds,
16 KiB request body, 128 records and 10 KiB of accumulated stream data.
No DNS, redirects, proxy, cookies, credentials, query strings, or arbitrary
methods. The sandbox network policy does not change. OSD has no backend,
resource grants or gestures and cannot request a service.

The route above is an example, not a declaration about Bonsai Agent's API.
The service or its adapter must implement this small protocol. This does not
add model management, audio/video, history storage, or host tool execution.
