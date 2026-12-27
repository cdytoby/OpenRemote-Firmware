#pragma once

#include <Arduino.h>
#include <WebServer.h>

class RemoteWebServer : public WebServer {
public:
  using WebServer::WebServer;
  // Frees every address set up by configureWebServer().
  void forgetRoutes() {
    while (_firstHandler) removeHandler(_firstHandler);
    _currentHandler = nullptr;
  }
};
