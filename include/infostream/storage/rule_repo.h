/*
 * rule_repo.h — 过滤规则数据访问对象
 *
 * 对应 info_rules 表, 使用预处理 SQL 进行所有数据库操作
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class RuleRepo {
public:
    RuleRepo() = default;

    std::optional<std::vector<InfoRule>> list_all();
    std::optional<std::vector<InfoRule>> list_enabled();
    std::optional<std::vector<InfoRule>> list_by_match_field(MatchField field);
    std::optional<InfoRule>              get_by_id(int id);

    std::optional<InfoRule> insert(const InfoRule& rule);
    bool update(const InfoRule& rule);
    bool remove(int id);
    bool set_enabled(int id, bool enabled);
};

}  // namespace infostream
