#pragma once

class RelayController;
class EspNowComms;

// Attach route handlers to the async web server
void setupWebServer(RelayController& relay, EspNowComms& espNow);

// Start listening on port 80
void startWebServer();
