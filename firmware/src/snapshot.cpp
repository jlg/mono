#include "snapshot.h"

#include <algorithm>
#include <iterator>

namespace mono {
bool Snapshot::append(Source source, const std::string& body) {
    Page page;
    if (seen.size() >= 16 || !decodePage(source, body, page))
        return false;
    if (page.status == Status::Unavailable) return seen.empty();
    if (!page.cursor.empty() && (!page.count() ||
        std::find(seen.begin(), seen.end(), page.cursor) != seen.end())) return false;
    if (!seen.empty() && (page.date != staged.date || page.status != staged.status ||
                          page.updated.instant != staged.updated.instant)) return false;
    seen.push_back(page.cursor);
    for (auto& h : page.hours) {
        if (!staged.hours.empty() && h.time.instant <= staged.hours.back().time.instant) return false;
        staged.hours.push_back(std::move(h));
    }
    for (auto& e : page.events) {
        if (!staged.events.empty() && e.start.instant < staged.events.back().start.instant) return false;
        staged.events.push_back(std::move(e));
    }
    std::move(page.allDay.begin(), page.allDay.end(), std::back_inserter(staged.allDay));
    staged.date = std::move(page.date);
    staged.cursor = std::move(page.cursor);
    staged.status = page.status;
    staged.updated = std::move(page.updated);
    return true;
}
}
