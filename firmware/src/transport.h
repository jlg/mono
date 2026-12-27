#pragma once

#include "api.h"

namespace mono {
struct Response {
    long status = 0;
    std::string body;
};

struct Transport {
    virtual ~Transport() = default;
    virtual bool start(Source source, const std::string& cursor = {}) = 0;
    virtual bool requestRefresh(Source source) = 0;
    virtual bool poll(Response& response) = 0;
    virtual void cancel() = 0;
};
}
