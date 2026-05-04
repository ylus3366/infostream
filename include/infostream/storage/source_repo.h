/*
 * source_repo.h — 信息源数据访问对象
 *
 * 对应 info_sources 表, 使用预处理 SQL 进行所有数据库操作
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class SourceRepo {
public:
    SourceRepo() = default;

    std::optional<std::vector<InfoSource>> list_all();
    std::optional<std::vector<InfoSource>> list_enabled();
    std::optional<InfoSource>              get_by_id(int id);
    std::optional<std::vector<InfoSource>> search_by_name(const std::string& keyword);

    std::optional<InfoSource> insert(const InfoSource& source);
    bool update(const InfoSource& source);
    bool remove(int id);
    bool set_enabled(int id, bool enabled);

    bool exists(int id);
    int  count();
};

}  // namespace infostream
