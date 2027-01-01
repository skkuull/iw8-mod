#include <std_include.hpp>
#include "http_server.hpp"
#include <charconv>

namespace demonware
{
 void http_server::respond(const unsigned int status, const std::string& body, const std::string& content_type, const std::string& headers)
 {
  const char* reason = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 401 ? "Unauthorized" : status == 404 ? "Not Found" : status == 413 ? "Payload Too Large" : "Not Implemented";
  send("HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\nContent-Type: " + content_type +
   "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: keep-alive\r\n" + headers + "\r\n" + body);
 }

 void http_server::on_disconnect(const SOCKET socket) { buffers_.erase(socket); }

 void http_server::handle(const SOCKET socket, const std::string& data)
 {
  auto& buffer = buffers_[socket];
  if (data.size() > 1024 * 1024 || buffer.size() > 1024 * 1024 - data.size())
  {
   respond(413, "{}"); close_connection(); buffer.clear(); return;
  }
  buffer += data;
  for (;;)
  {
   const auto header_end = buffer.find("\r\n\r\n");
   if (header_end == std::string::npos)
   {
    if (buffer.size() > 16384) { respond(400, "{}"); close_connection(); buffer.clear(); }
    return;
   }
   const auto first_line = buffer.find("\r\n");
   const auto first_space = buffer.find(' ');
   const auto second_space = buffer.find(' ', first_space == std::string::npos ? 0 : first_space + 1);
   bool valid = header_end <= 16384 && first_space < second_space && second_space < first_line &&
    buffer.substr(second_space + 1, first_line - second_space - 1) == "HTTP/1.1";
   size_t content_length = 0;
   bool seen_length = false;
   for (auto pos = first_line + 2; valid && pos < header_end;)
   {
    const auto end = buffer.find("\r\n", pos);
    const auto colon = buffer.find(':', pos);
    if (colon == std::string::npos || colon >= end) { valid = false; break; }
    auto key = buffer.substr(pos, colon - pos);
    std::transform(key.begin(), key.end(), key.begin(), [](const unsigned char c) { return static_cast<char>(tolower(c)); });
    auto value_start = buffer.find_first_not_of(" \t", colon + 1);
    if (value_start == std::string::npos || value_start > end) value_start = end;
    auto value_end = end;
    while (value_end > value_start && (buffer[value_end - 1] == ' ' || buffer[value_end - 1] == '\t')) --value_end;
    if (key == "transfer-encoding") valid = false;
    if (key == "content-length")
    {
     const auto [last, error] = std::from_chars(buffer.data() + value_start, buffer.data() + value_end, content_length);
     valid = !seen_length && error == std::errc{} && last == buffer.data() + value_end && content_length <= 1000000;
     seen_length = true;
    }
    pos = end + 2;
   }
   if (!valid) { respond(400, "{}"); close_connection(); buffer.clear(); return; }
   const auto total = header_end + 4 + content_length;
   if (buffer.size() < total) return;
   http_request value{buffer.substr(0, first_space), buffer.substr(first_space + 1, second_space - first_space - 1), buffer.substr(header_end + 4, content_length)};
   buffer.erase(0, total);
   request(value);
   if (buffer.empty()) return;
  }
 }
}
