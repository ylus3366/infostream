/*
 * types.h — InfoStream 公共数据类型定义
 *
 * 严格对齐 infostream 数据库四张核心表:
 *   info_sources / info_items / info_tags / info_rules
 *
 * 编码规范: C++17, enum class, struct 实体, snake_case 成员
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace infostream {

// ============================================================================
// 枚举定义 — 与 MySQL ENUM 字段完全对齐
// ============================================================================

/** 信息源类型 — 对应 info_sources.source_type ENUM('rss','atom','web','api') */
enum class SourceType { RSS, ATOM, WEB, API };

/** 规则匹配字段 — 对应 info_rules.match_field ENUM('title','content','author','tags') */
enum class MatchField { TITLE, CONTENT, AUTHOR, TAGS };

/** 规则执行动作 — 对应 info_rules.rule_action ENUM('tag','skip','star') */
enum class RuleAction { TAG, SKIP, STAR };

// ============================================================================
// 枚举 ↔ 字符串 转换工具
// ============================================================================

inline const char* source_type_to_str(SourceType t) noexcept {
    switch (t) {
        case SourceType::RSS:  return "rss";
        case SourceType::ATOM: return "atom";
        case SourceType::WEB:  return "web";
        case SourceType::API:  return "api";
    }
    return "rss";
}

inline SourceType source_type_from_str(const std::string& s) {
    if (s == "atom") return SourceType::ATOM;
    if (s == "web")  return SourceType::WEB;
    if (s == "api")  return SourceType::API;
    return SourceType::RSS;
}

inline const char* match_field_to_str(MatchField f) noexcept {
    switch (f) {
        case MatchField::TITLE:   return "title";
        case MatchField::CONTENT: return "content";
        case MatchField::AUTHOR:  return "author";
        case MatchField::TAGS:    return "tags";
    }
    return "title";
}

inline MatchField match_field_from_str(const std::string& s) {
    if (s == "content") return MatchField::CONTENT;
    if (s == "author")  return MatchField::AUTHOR;
    if (s == "tags")    return MatchField::TAGS;
    return MatchField::TITLE;
}

inline const char* rule_action_to_str(RuleAction a) noexcept {
    switch (a) {
        case RuleAction::TAG:  return "tag";
        case RuleAction::SKIP: return "skip";
        case RuleAction::STAR: return "star";
    }
    return "tag";
}

inline RuleAction rule_action_from_str(const std::string& s) {
    if (s == "skip") return RuleAction::SKIP;
    if (s == "star") return RuleAction::STAR;
    return RuleAction::TAG;
}

// ============================================================================
// 实体结构 — 严格对齐 schema.sql 表字段
// ============================================================================

/**
 * 信息源配置实体 — 对应 info_sources 表
 */
struct InfoSource {
    int         id             = 0;
    std::string name;                     // 信息源名称
    std::string url;                      // 信息源 URL
    SourceType  source_type     = SourceType::RSS;   // 源类型
    int         fetch_interval  = 3600;              // 抓取间隔(秒)
    bool        enabled         = true;              // 是否启用
    std::string tags;                          // 逗号分隔标签
    std::string created_at;                    // 创建时间
    std::string updated_at;                    // 更新时间
};

/**
 * 抓取条目实体 — 对应 info_items 表
 */
struct InfoItem {
    int                        id         = 0;
    int                        source_id  = 0;         // FK→info_sources
    std::string                title;
    std::string                url;                    // 原文链接(唯一)
    std::string                summary;
    std::string                content;                // TEXT, 可为空串
    std::string                author;
    std::optional<std::string> published;              // 原文发布时间(可为 NULL)
    std::string                fetched_at;
    bool                       is_read    = false;
    bool                       is_starred = false;
    std::string                tags;                   // 逗号分隔标签
};

/**
 * 标签定义实体 — 对应 info_tags 表
 */
struct InfoTag {
    int         id    = 0;
    std::string name;                     // 标签名(唯一)
    std::string color = "#4A90D9";        // 颜色 HEX 格式
};

/**
 * 过滤规则实体 — 对应 info_rules 表
 */
struct InfoRule {
    int         id          = 0;
    MatchField  match_field = MatchField::TITLE;
    std::string keyword;
    RuleAction  rule_action = RuleAction::TAG;
    std::string target;                    // 动作参数(标签名等)
    bool        enabled     = true;
};

// ============================================================================
// 查询辅助结构
// ============================================================================

/** 条目列表查询过滤条件 */
struct ItemFilter {
    std::optional<int>  source_id;   // 按信息源过滤
    std::optional<bool> is_read;     // 按已读/未读过滤
    std::optional<bool> is_starred;  // 按星标过滤
    std::string         keyword;     // 标题关键词搜索
    std::string         tags;        // 按标签过滤
};

}  // namespace infostream
