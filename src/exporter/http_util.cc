#include "http_util.h"

#include <string>
#include <utility>

#include "exporter/util.h"

bool compress_http_response(
    std::string_view accept_encoding,
    boost::beast::http::response<boost::beast::http::string_body> &response) {
  namespace http = boost::beast::http;

  if (response.body().empty()) {
    return false;
  }

  std::string compressed;
  const char *encoding = nullptr;
  switch (http_negotiate_content_encoding(accept_encoding)) {
  case http_content_encoding::gzip:
    if (gzip_compress(response.body(), compressed)) {
      encoding = "gzip";
    }
    break;
  case http_content_encoding::zstd:
    if (zstd_compress(response.body(), compressed)) {
      encoding = "zstd";
    }
    break;
  case http_content_encoding::identity:
    return false;
  }
  if (!encoding) {
    return false;
  }

  response.body() = std::move(compressed);
  response.set(http::field::content_encoding, encoding);
  response.set("Vary", "Accept-Encoding");
  return true;
}
