#pragma once
#include "tcp_server.hpp"

namespace demonware
{
 struct http_request
 {
  std::string method;
  std::string target;
  std::string body;
 };

 class http_server : public tcp_server
 {
 public:
  using tcp_server::tcp_server;

 protected:
  virtual void request(const http_request& value) = 0;
  void respond(unsigned int status, const std::string& body, const std::string& content_type = "application/json", const std::string& headers = {});

 private:
  std::unordered_map<SOCKET, std::string> buffers_;
  void handle(SOCKET socket, const std::string& data) override;
  void on_disconnect(SOCKET socket) override;
 };
}
