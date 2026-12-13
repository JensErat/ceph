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

// Returns true if the Accept-Encoding header value allows a gzip response.
bool http_accepts_gzip(std::string_view accept_encoding);

// Compresses data into out as a gzip stream. Returns false on error.
bool gzip_compress(std::string_view data, std::string &out);
