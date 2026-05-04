/*
 * tag_service.cc — 标签定义业务服务层实现
 */

#include "infostream/service/tag_service.h"
#include "infostream/storage/tag_repo.h"
#include "infostream/common/logger.h"

#include <cctype>

namespace infostream {

TagService::TagService(TagRepo& repo) : m_repo(repo) {}

std::optional<std::vector<InfoTag>> TagService::get_all_tags() {
    return m_repo.list_all();
}

std::optional<InfoTag> TagService::get_tag_by_id(int id) {
    if (id <= 0) return std::nullopt;
    return m_repo.get_by_id(id);
}

std::optional<InfoTag> TagService::get_tag_by_name(const std::string& name) {
    if (name.empty()) return std::nullopt;
    return m_repo.get_by_name(name);
}

std::optional<InfoTag> TagService::create_tag(const InfoTag& tag) {
    if (tag.name.empty()) {
        LOG_WARN("create_tag: name is empty");
        return std::nullopt;
    }
    if (tag.name.length() > 100) {
        LOG_WARN("create_tag: name exceeds 100 characters");
        return std::nullopt;
    }
    if (m_repo.exists_by_name(tag.name)) {
        LOG_WARN("create_tag: tag name already exists: " + tag.name);
        return std::nullopt;
    }
    if (!is_valid_color(tag.color)) {
        LOG_WARN("create_tag: invalid color format: " + tag.color);
        return std::nullopt;
    }
    return m_repo.insert(tag);
}

bool TagService::update_tag(const InfoTag& tag) {
    if (tag.id <= 0) return false;
    if (tag.name.empty()) return false;
    if (!is_valid_color(tag.color)) return false;

    auto existing = m_repo.get_by_name(tag.name);
    if (existing.has_value() && existing->id != tag.id) {
        LOG_WARN("update_tag: name conflict with tag id=" +
                 std::to_string(existing->id));
        return false;
    }
    return m_repo.update(tag);
}

bool TagService::delete_tag(int id) {
    if (id <= 0) return false;
    return m_repo.remove(id);
}

bool TagService::is_valid_color(const std::string& color) {
    if (color.length() != 7) return false;
    if (color[0] != '#') return false;
    for (size_t i = 1; i < 7; ++i) {
        if (!std::isxdigit(static_cast<unsigned char>(color[i]))) return false;
    }
    return true;
}

}  // namespace infostream
