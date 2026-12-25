#include "client.h"
#include <cstring>

namespace mono {
Client::Client(std::string certificate, const char* token, unsigned short port)
    : certificate(std::move(certificate)),
      base("https://127.0.0.1:" + std::to_string(port) + "/api/v1/") {
    if (!token || !*token || this->certificate.empty()) return;
    size_t n = std::strspn(token, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._~+/-");
    size_t padding = std::strspn(token+n, "=");
    if (!n || n > 128 || padding > 2 || token[n+padding]) return;
    multi = curl_multi_init();
    headers = curl_slist_append(nullptr, (std::string("Authorization: Bearer ") + token).c_str());
}

Client::~Client() {
    cancel();
    if (multi) curl_multi_cleanup(multi);
    curl_slist_free_all(headers);
}

void Client::cancel() {
    if (!request) return;
    curl_multi_remove_handle(multi, request);
    curl_easy_cleanup(request);
    request = nullptr;
    body.clear();
}

size_t Client::receive(char* data, size_t size, size_t count, void* context) {
    auto& client = *static_cast<Client*>(context);
    long status = 0;
    curl_easy_getinfo(client.request, CURLINFO_RESPONSE_CODE, &status);
    auto max = status == 200 ? client.capacity : 256;
    size_t bytes = size * count;
    if (bytes > max - client.body.size()) return 0;
    client.body.append(data, bytes);
    return bytes;
}

bool Client::start(Source source, const std::string& cursor) {
    const char* path = source == Source::Dashboard ? "dashboard" :
                       source == Source::Agenda ? "calendar/today" : "weather/hourly";
    auto url = base + path;
    if (!cursor.empty()) url += "?cursor=" + cursor;
    return begin(url, false, limit(source));
}

bool Client::requestRefresh(Source source) {
    if (source == Source::Dashboard) return false;
    return begin(base + (source == Source::Agenda ? "calendar/refresh" : "weather/refresh"), true, 0);
}

bool Client::begin(const std::string& url, bool post, size_t maxBody) {
    if (!valid() || request) return false;
    capacity = maxBody;
    request = curl_easy_init();
    if (!request) return false;
    if (curl_easy_setopt(request, CURLOPT_URL, url.c_str()) ||
        (post && curl_easy_setopt(request, CURLOPT_POSTFIELDS, "")) ||
        curl_easy_setopt(request, CURLOPT_PROXY, "") ||
        curl_easy_setopt(request, CURLOPT_CAINFO, certificate.c_str()) ||
        curl_easy_setopt(request, CURLOPT_HTTPHEADER, headers) ||
        curl_easy_setopt(request, CURLOPT_TIMEOUT_MS, 4000L) ||
        curl_easy_setopt(request, CURLOPT_WRITEFUNCTION, receive) ||
        curl_easy_setopt(request, CURLOPT_WRITEDATA, this) ||
        curl_multi_add_handle(multi, request) != CURLM_OK) {
        cancel();
        return false;
    }
    return true;
}

bool Client::poll(Response& response) {
    if (!request) return false;
    int running = 0;
    auto result = curl_multi_perform(multi, &running);
    if (result == CURLM_OK && running) return false;
    response = {};
    int queued;
    while (auto* message = curl_multi_info_read(multi, &queued)) {
        if (message->msg != CURLMSG_DONE || message->easy_handle != request ||
            message->data.result != CURLE_OK) continue;
        char* type = nullptr;
        curl_easy_getinfo(request, CURLINFO_CONTENT_TYPE, &type);
        long status = 0;
        curl_easy_getinfo(request, CURLINFO_RESPONSE_CODE, &status);
        if (status != 202 && (!type || std::strcmp(type, "application/json"))) continue;
        response.status = status;
        response.body = std::move(body);
    }
    cancel();
    return true;
}
}
