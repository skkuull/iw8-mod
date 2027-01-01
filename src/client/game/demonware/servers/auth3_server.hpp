#pragma once
#include "http_server.hpp"

namespace demonware
{
 class auth3_server final : public http_server
 {
 public:
  using http_server::http_server;
 private:
  void request(const http_request& value) override;
 };
}
