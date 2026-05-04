/*
 * item_repo.h — 抓取条目数据访问对象
 *
 * 对应 info_items 表, 使用预处理 SQL 进行所有数据库操作
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class ItemRepo {
public:
    ItemRepo() = default;

    std::optional<std::vector<InfoItem>> list(int page, int page_size,
                                               const ItemFilter& filter = {});

    std::optional<InfoItem>              get_by_id(int id);
    std::optional<std::vector<InfoItem>> list_by_source(int source_id);

    std::optional<InfoItem> insert(const InfoItem& item);
    int  insert_batch(const std::vector<InfoItem>& items);

    bool update(const InfoItem& item);
    bool remove(int id);
    int  remove_by_source(int source_id);

    bool mark_read(int id, bool is_read);
    bool mark_starred(int id, bool is_starred);
    bool update_tags(int id, const std::string& tags);

    bool exists_by_url(const std::string& url);
    int  count(const ItemFilter& filter = {});
};

}  // namespace infostream
