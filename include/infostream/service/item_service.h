/*
 * item_service.h — 抓取条目业务服务层
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class ItemRepo;

class ItemService {
public:
    explicit ItemService(ItemRepo& repo);

    std::optional<std::vector<InfoItem>> get_items(int page, int page_size,
                                                    const ItemFilter& filter = {});
    std::optional<InfoItem>              get_item_by_id(int id);
    std::optional<std::vector<InfoItem>> get_items_by_source(int source_id);

    std::optional<InfoItem> save_item(const InfoItem& item);
    int  save_items_batch(const std::vector<InfoItem>& items);

    bool update_item(const InfoItem& item);
    bool delete_item(int id);

    bool mark_as_read(int id);
    bool mark_as_unread(int id);
    bool star_item(int id);
    bool unstar_item(int id);
    bool update_item_tags(int id, const std::string& tags);

    bool url_exists(const std::string& url);
    int  get_item_count(const ItemFilter& filter = {});

private:
    ItemRepo& m_repo;
};

}  // namespace infostream
