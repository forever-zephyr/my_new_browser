#pragma once
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace mb {
namespace fs = std::filesystem;
using std::string;
using Error = std::runtime_error;
constexpr size_t config_limit = 512 * 1024;
constexpr size_t page_limit = 6 * 1024 * 1024;
const char* version();
bool is_url(const string&);
string address(string input);
string resolve(const string& base, string ref);
struct Config {
    string home = "https://example.org/";
    std::vector<string> bookmarks;
    int zoom = 100;
    bool javascript = true;
    bool toggle(const string& url);
    string dump() const;
    static Config parse(const string&);
};
struct Page {
    string title, text;
    std::vector<string> links;
};
Page render(const string& url, const string& html);
string read(const fs::path&);
string readBounded(const fs::path&,size_t limit);
void save(const fs::path&, const string&);
Config load(const fs::path&);
struct Credentials { string user, pass; };
struct Response {
    int code{};
    string body, etag, url;
};
struct Request {
    string url;
    bool dav = false;
    Credentials auth{};
    bool put = false;
    string body{}, condition{};
};
Response transfer(const Request&);
struct Decision { string action, value; };
Decision decide(const string& mode, const string& local, const string& remote,
                const string& baseline);
string sync(const fs::path& file, const string& mode, const string& url, const Credentials&);
}
