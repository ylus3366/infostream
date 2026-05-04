/*
 * source_service.cc — 信息源业务服务层实现
 */

#include "infostream/service/source_service.h"
#include "infostream/storage/source_repo.h"
#include "infostream/common/logger.h"

namespace infostream {

SourceService::SourceService(SourceRepo& repo) : m_repo(repo) {}

std::optional<std::vector<InfoSource>> SourceService::get_all_sources() {
    return m_repo.list_all();
}

std::optional<std::vector<InfoSource>> SourceService::get_enabled_sources() {
    return m_repo.list_enabled();
}

std::optional<InfoSource> SourceService::get_source_by_id(int id) {
    return m_repo.get_by_id(id);
}

std::optional<std::vector<InfoSource>> SourceService::search_sources(const std::string& keyword) {
    if (keyword.empty()) return m_repo.list_all();
    return m_repo.search_by_name(keyword);
}

std::optional<InfoSource> SourceService::add_source(const InfoSource& source) {
    std::string err = validate(source);
    if (!err.empty()) {
        LOG_WARN("add_source validation failed: " + err);
        return std::nullopt;
    }
    return m_repo.insert(source);
}

bool SourceService::update_source(const InfoSource& source) {
    if (source.id <= 0) {
        LOG_WARN("update_source: invalid id " + std::to_string(source.id));
        return false;
    }
    std::string err = validate(source);
    if (!err.empty()) {
        LOG_WARN("update_source validation failed: " + err);
        return false;
    }
    return m_repo.update(source);
}

bool SourceService::delete_source(int id) {
    if (id <= 0) return false;
    return m_repo.remove(id);
}

bool SourceService::toggle_source(int id, bool enabled) {
    if (id <= 0) return false;
    return m_repo.set_enabled(id, enabled);
}

int SourceService::get_source_count() {
    return m_repo.count();
}

std::string SourceService::validate(const InfoSource& source) {
    if (source.name.empty())                     return "name is required";
    if (source.name.length() > 255)              return "name exceeds 255 characters";
    if (source.url.empty())                      return "url is required";
    if (source.url.length() > 2048)              return "url exceeds 2048 characters";
    if (source.url.find("http://")  != 0 &&
        source.url.find("https://") != 0)        return "url must start with http:// or https://";
    if (source.fetch_interval < 60)              return "fetch_interval must be at least 60 seconds";
    if (source.fetch_interval > 86400)           return "fetch_interval must not exceed 86400 seconds (24h)";
    if (source.tags.length() > 500)              return "tags exceed 500 characters";
    return {};
}

}  // namespace infostream
