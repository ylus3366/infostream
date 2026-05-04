/*
 * rule_service.cc — 过滤规则业务服务层实现
 */

#include "infostream/service/rule_service.h"
#include "infostream/storage/rule_repo.h"
#include "infostream/common/logger.h"

#include <algorithm>
#include <cctype>

namespace infostream {

RuleService::RuleService(RuleRepo& repo) : m_repo(repo) {}

std::optional<std::vector<InfoRule>> RuleService::get_all_rules() {
    return m_repo.list_all();
}

std::optional<std::vector<InfoRule>> RuleService::get_enabled_rules() {
    return m_repo.list_enabled();
}

std::optional<std::vector<InfoRule>> RuleService::get_rules_by_field(MatchField field) {
    return m_repo.list_by_match_field(field);
}

std::optional<InfoRule> RuleService::get_rule_by_id(int id) {
    if (id <= 0) return std::nullopt;
    return m_repo.get_by_id(id);
}

std::optional<InfoRule> RuleService::create_rule(const InfoRule& rule) {
    std::string err = validate(rule);
    if (!err.empty()) {
        LOG_WARN("create_rule validation failed: " + err);
        return std::nullopt;
    }
    return m_repo.insert(rule);
}

bool RuleService::update_rule(const InfoRule& rule) {
    if (rule.id <= 0) return false;
    std::string err = validate(rule);
    if (!err.empty()) {
        LOG_WARN("update_rule validation failed: " + err);
        return false;
    }
    return m_repo.update(rule);
}

bool RuleService::delete_rule(int id) {
    if (id <= 0) return false;
    return m_repo.remove(id);
}

bool RuleService::toggle_rule(int id, bool enabled) {
    if (id <= 0) return false;
    return m_repo.set_enabled(id, enabled);
}

RuleService::RuleResult RuleService::apply_rules(const InfoItem& item) {
    RuleResult result;

    auto rules_opt = m_repo.list_enabled();
    if (!rules_opt.has_value()) return result;

    for (const auto& rule : *rules_opt) {
        // 确定匹配目标字符串
        std::string target_text;
        switch (rule.match_field) {
            case MatchField::TITLE:   target_text = item.title;   break;
            case MatchField::CONTENT: target_text = item.content; break;
            case MatchField::AUTHOR:  target_text = item.author;  break;
            case MatchField::TAGS:    target_text = item.tags;    break;
        }

        // 子串匹配(大小写不敏感)
        auto it = std::search(
            target_text.begin(), target_text.end(),
            rule.keyword.begin(), rule.keyword.end(),
            [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) ==
                       std::tolower(static_cast<unsigned char>(b));
            });

        if (it == target_text.end()) continue;

        // 执行动作
        switch (rule.rule_action) {
            case RuleAction::SKIP:
                result.skip = true;
                return result;                  // SKIP 最高优先级
            case RuleAction::STAR:
                result.star = true;
                break;
            case RuleAction::TAG:
                if (!rule.target.empty()) {
                    if (!result.add_tags.empty()) result.add_tags += ",";
                    result.add_tags += rule.target;
                }
                break;
        }
    }
    return result;
}

std::string RuleService::validate(const InfoRule& rule) {
    if (rule.keyword.empty())                           return "keyword is required";
    if (rule.keyword.length() > 255)                    return "keyword exceeds 255 characters";
    if (rule.rule_action == RuleAction::TAG &&
        rule.target.empty())                            return "target tag name is required when action is 'tag'";
    if (rule.target.length() > 255)                     return "target exceeds 255 characters";
    return {};
}

}  // namespace infostream
