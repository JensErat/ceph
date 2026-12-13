#include "util.h"

#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/replace.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <zlib.h>

#include "common/debug.h"

#define dout_context g_ceph_context
#define dout_subsys ceph_subsys_ceph_exporter

BlockTimer::BlockTimer(std::string_view file, std::string_view function)
	: file(file),
    function(function) {
	t1 = clock_t::now();
}
BlockTimer::~BlockTimer() {
  dout(20) << file << ":" << function << ": " << get_ms() << "ms" << dendl;
}

// useful with stop
double BlockTimer::get_ms() const {
	using milliseconds_t = std::chrono::duration<double, std::milli>;
	return std::chrono::duration_cast<milliseconds_t>(t2 - t1).count();
}

// Manually stop the timer as you might want to get the time
void BlockTimer::stop() {
	if (!stopped) {
		stopped = true;
		t2 = clock_t::now();
	}
}

std::string read_file_to_string(std::string path) {
	std::ifstream is(path);
	std::stringstream buffer;
	buffer << is.rdbuf();
	return buffer.str();
}

// Must be kept in sync with promethize() in src/pybind/mgr/prometheus/module.py
void promethize(std::string &name) {
  if (name[name.size() - 1] == '-') {
    name[name.size() - 1] = '_';
    name += "minus";
  }

  auto should_be_underscore = [](char ch) {
    return ch == '.' || ch == '/' || ch == ' ' || ch == '-';
  };
  std::replace_if(name.begin(), name.end(), should_be_underscore, '_');

  boost::replace_all(name, "::", "_");
  boost::replace_all(name, "+", "_plus");

  name = "ceph_" + name;
}

namespace {

std::string_view trim(std::string_view sv) {
  while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) {
    sv.remove_prefix(1);
  }
  while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) {
    sv.remove_suffix(1);
  }
  return sv;
}

bool ascii_iequals(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (size_t i = 0; i < a.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(a[i])) !=
        std::tolower(static_cast<unsigned char>(b[i]))) {
      return false;
    }
  }
  return true;
}

} // namespace

bool http_accepts_gzip(std::string_view accept_encoding) {
  bool gzip_seen = false;
  bool gzip_acceptable = false;
  bool wildcard_seen = false;
  bool wildcard_acceptable = false;

  while (!accept_encoding.empty()) {
    size_t comma = accept_encoding.find(',');
    std::string_view item = trim(accept_encoding.substr(0, comma));
    if (comma == std::string_view::npos) {
      accept_encoding = {};
    } else {
      accept_encoding.remove_prefix(comma + 1);
    }
    if (item.empty()) {
      continue;
    }

    // A coding can be followed by parameters, e.g. "gzip;q=0.5".
    std::string_view coding = item;
    double q = 1.0;
    size_t semicolon = item.find(';');
    if (semicolon != std::string_view::npos) {
      coding = trim(item.substr(0, semicolon));
      std::string_view params = item.substr(semicolon + 1);
      while (!params.empty()) {
        size_t next = params.find(';');
        std::string_view param = trim(params.substr(0, next));
        params = next == std::string_view::npos ? std::string_view{}
                                               : params.substr(next + 1);
        size_t eq = param.find('=');
        if (eq == std::string_view::npos) {
          continue;
        }
        if (ascii_iequals(trim(param.substr(0, eq)), "q")) {
          std::string value(trim(param.substr(eq + 1)));
          char *end = nullptr;
          double parsed = std::strtod(value.c_str(), &end);
          if (end != value.c_str() && *end == '\0' && parsed >= 0.0 &&
              parsed <= 1.0) {
            q = parsed;
          }
        }
      }
    }
    coding = trim(coding);

    if (ascii_iequals(coding, "gzip") || ascii_iequals(coding, "x-gzip")) {
      gzip_seen = true;
      gzip_acceptable = q > 0.0;
    } else if (coding == "*") {
      wildcard_seen = true;
      wildcard_acceptable = q > 0.0;
    }
  }

  // An explicit entry for gzip takes precedence over the wildcard.
  if (gzip_seen) {
    return gzip_acceptable;
  }
  if (wildcard_seen) {
    return wildcard_acceptable;
  }
  return false;
}

bool gzip_compress(std::string_view data, std::string &out) {
  z_stream zs{};
  // MAX_WBITS selects the zlib format; adding 16 selects the gzip wrapper.
  if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, MAX_WBITS + 16, 8,
                  Z_DEFAULT_STRATEGY) != Z_OK) {
    return false;
  }

  out.clear();
  const Bytef *in = reinterpret_cast<const Bytef *>(data.data());
  size_t remaining = data.size();
  char buffer[32768];
  int ret = Z_OK;
  while (ret != Z_STREAM_END) {
    // avail_in is a uInt, so feed the input in chunks if necessary.
    if (zs.avail_in == 0 && remaining > 0) {
      uInt chunk = static_cast<uInt>(
          std::min<size_t>(remaining, std::numeric_limits<uInt>::max()));
      zs.next_in = const_cast<Bytef *>(in);
      zs.avail_in = chunk;
      in += chunk;
      remaining -= chunk;
    }
    zs.next_out = reinterpret_cast<Bytef *>(buffer);
    zs.avail_out = sizeof(buffer);
    ret = deflate(&zs, remaining == 0 ? Z_FINISH : Z_NO_FLUSH);
    if (ret != Z_OK && ret != Z_STREAM_END) {
      deflateEnd(&zs);
      out.clear();
      return false;
    }
    out.append(buffer, sizeof(buffer) - zs.avail_out);
  }
  deflateEnd(&zs);
  return true;
}
