/*
 * item_service.cc — 抓取条目业务服务层实现
 */

#include "infostream/service/item_service.h"
#include "infostream/storage/item_repo.h"
#include "infostream/common/logger.h"

namespace infostream {

ItemService::ItemService(ItemRepo& repo) : m_repo(repo) {}

std::optional<std::vector<InfoItem>> ItemService::get_items(int page, int page_size,
                                                             const ItemFilter& filter) {
    if (page < 1) page = 1;
    if (page_size < 1 || page_size > 200) page_size = 20;
    return m_repo.list(page, page_size, filter);
}

std::optional<InfoItem> ItemService::get_item_by_id(int id) {
    if (id <= 0) return std::nullopt;
    return m_repo.get_by_id(id);
}

std::optional<std::vector<InfoItem>> ItemService::get_items_by_source(int source_id) {
    if (source_id <= 0) return std::nullopt;
    return m_repo.list_by_source(source_id);
}

std::optional<InfoItem> ItemService::save_item(const InfoItem& item) {
    if (item.title.empty()) { LOG_WARN("save_item: title is empty"); return std::nullopt; }
    if (item.url.empty())   { LOG_WARN("save_item: url is empty");   return std::nullopt; }

    if (m_repo.exists_by_url(item.url)) {
        LOG_WARN("save_item: duplicate URL, skip: " + item.url);
        return std::nullopt;
    }
    return m_repo.insert(item);
}

int ItemService::save_items_batch(const std::vector<InfoItem>& items) {
    std::vector<InfoItem> candidates;
    for (const auto& item : items) {
        if (item.title.empty() || item.url.empty()) continue;
        if (m_repo.exists_by_url(item.url)) continue;
        candidates.push_back(item);
    }
    if (candidates.empty()) return 0;
    return m_repo.insert_batch(candidates);
}

bool ItemService::update_item(const InfoItem& item) {
    if (item.id <= 0) return false;
    if (item.title.empty()) return false;
    return m_repo.update(item);
}

bool ItemService::delete_item(int id) {
    if (id <= 0) return false;
    return m_repo.remove(id);
}

bool ItemService::mark_as_read(int id)   { return m_repo.mark_read(id, true); }
bool ItemService::mark_as_unread(int id) { return m_repo.mark_read(id, false); }
bool ItemService::star_item(int id)      { return m_repo.mark_starred(id, true); }
bool ItemService::unstar_item(int id)    { return m_repo.mark_starred(id, false); }

bool ItemService::update_item_tags(int id, const std::string& tags) {
    if (id <= 0) return false;
    return m_repo.update_tags(id, tags);
}

bool ItemService::url_exists(const std::string& url) {
    return m_repo.exists_by_url(url);
}

int ItemService::get_item_count(const ItemFilter& filter) {
    return m_repo.count(filter);
}

}  // namespace infostream
