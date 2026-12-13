#include "common/hostname.h"
#include <chrono>
#include <string>
#include <string_view>

class BlockTimer {
 public:
	BlockTimer(std::string_view file, std::string_view function);
	~BlockTimer();
	void stop();
	double get_ms() const;
 private:
	const std::string_view file;
	const std::string_view function;
	bool stopped = false;
	using clock_t = std::chrono::steady_clock;
	clock_t::time_point t1;
	clock_t::time_point t2;
};

std::string read_file_to_string(std::string path);

void promethize(std::string &name);

// Content encodings the exporter can use for HTTP responses.
enum class http_content_encoding {
  identity,
  gzip,
  zstd,
};

// Selects the best supported content encoding from an Accept-Encoding value.
// zstd is only selected when the client explicitly asks for it.
http_content_encoding http_negotiate_content_encoding(
    std::string_view accept_encoding);

// Compresses data into out as a gzip or zstd stream. Returns false on error.
bool gzip_compress(std::string_view data, std::string &out);
bool zstd_compress(std::string_view data, std::string &out);
