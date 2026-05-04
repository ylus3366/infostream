/*
 * rule_service.h — 过滤规则业务服务层
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class RuleRepo;

class RuleService {
public:
    explicit RuleService(RuleRepo& repo);

    std::optional<std::vector<InfoRule>> get_all_rules();
    std::optional<std::vector<InfoRule>> get_enabled_rules();
    std::optional<std::vector<InfoRule>> get_rules_by_field(MatchField field);
    std::optional<InfoRule>              get_rule_by_id(int id);

    std::optional<InfoRule> create_rule(const InfoRule& rule);
    bool update_rule(const InfoRule& rule);
    bool delete_rule(int id);
    bool toggle_rule(int id, bool enabled);

    /**
     * 对单个条目应用所有已启用规则
     *
     * 返回规则应用结果(是否被 skip/tag/star)
     */
    struct RuleResult {
        bool        skip = false;
        std::string add_tags;
        bool        star = false;
    };

    RuleResult apply_rules(const InfoItem& item);

private:
    std::string validate(const InfoRule& rule);
    RuleRepo& m_repo;
};

}  // namespace infostream
