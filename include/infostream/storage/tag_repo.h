/*
 * tag_repo.h — 标签定义数据访问对象
 *
 * 对应 info_tags 表, 使用预处理 SQL 进行所有数据库操作
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class TagRepo {
public:
    TagRepo() = default;

    std::optional<std::vector<InfoTag>> list_all();
    std::optional<InfoTag>              get_by_id(int id);
    std::optional<InfoTag>              get_by_name(const std::string& name);

    std::optional<InfoTag> insert(const InfoTag& tag);
    bool update(const InfoTag& tag);
    bool remove(int id);

    bool exists_by_name(const std::string& name);
};

}  // namespace infostream
