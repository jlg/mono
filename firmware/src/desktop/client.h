#pragma once

#include "api.h"
#include <curl/curl.h>

namespace mono {
struct Response {
    long status = 0;
    std::string body;
};

struct Transport {
    virtual ~Transport() = default;
    virtual bool start(Source source, const std::string& cursor = {}) = 0;
    virtual bool poll(Response& response) = 0;
    virtual void cancel() = 0;
};

// One loopback transfer at a time. The SDL loop polls without waiting for I/O.
class Client final : public Transport {
public:
    Client(std::string certificate, const char* token, unsigned short port = 8443);
    ~Client() override;
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    bool valid() const { return headers && multi; }
    bool start(Source source, const std::string& cursor = {}) override;
    bool poll(Response& response) override;
    void cancel() override;

private:
    static size_t receive(char* data, size_t size, size_t count, void* context);
    std::string certificate, base;
    curl_slist* headers = nullptr;
    CURLM* multi = nullptr;
    CURL* request = nullptr;
    size_t capacity = 0;
    std::string body;
};
}
