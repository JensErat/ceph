#pragma once

#include <string_view>

#include <boost/beast/http.hpp>

// Compresses the body of response according to the Accept-Encoding header
// value and sets Content-Encoding and Vary. Returns true if the body was
// compressed.
bool compress_http_response(
    std::string_view accept_encoding,
    boost::beast::http::response<boost::beast::http::string_body> &response);
