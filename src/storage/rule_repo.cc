/*
 * rule_repo.cc — 过滤规则数据访问对象实现
 *
 * 对应 info_rules 表, 全部使用 MySQL 预处理语句
 */

#include "infostream/storage/rule_repo.h"
#include "infostream/storage/database.h"

#include <cstring>

namespace infostream {

static constexpr size_t BUF_ENUM    = 11;
static constexpr size_t BUF_KEYWORD = 256;
static constexpr size_t BUF_TARGET  = 256;

namespace {

void fill_rule(InfoRule& r, int id,
               const char* match_buf,   unsigned long len_match,
               const char* kw_buf,      unsigned long len_kw,
               const char* action_buf,  unsigned long len_action,
               const char* target_buf,  unsigned long len_target,
               int enabled_int) {
    r.id          = id;
    r.match_field = match_field_from_str(std::string(match_buf, len_match));
    r.keyword.assign(kw_buf, len_kw);
    r.rule_action = rule_action_from_str(std::string(action_buf, len_action));
    r.target.assign(target_buf, len_target);
    r.enabled     = (enabled_int != 0);
}

void bind_rule_result_columns(ScopedStmt& stmt, MYSQL_BIND* bind,
                              int& id, char* match_buf, unsigned long* len_match,
                              char* kw_buf,     unsigned long* len_kw,
                              char* action_buf, unsigned long* len_action,
                              char* target_buf, unsigned long* len_target,
                              int& enabled_int) {
    memset(bind, 0, 6 * sizeof(MYSQL_BIND));
    bind[0].buffer_type   = MYSQL_TYPE_LONG;   bind[0].buffer = &id;
    bind[1].buffer_type   = MYSQL_TYPE_STRING; bind[1].buffer = match_buf;
    bind[1].buffer_length = BUF_ENUM;           bind[1].length  = len_match;
    bind[2].buffer_type   = MYSQL_TYPE_STRING; bind[2].buffer = kw_buf;
    bind[2].buffer_length = BUF_KEYWORD;        bind[2].length  = len_kw;
    bind[3].buffer_type   = MYSQL_TYPE_STRING; bind[3].buffer = action_buf;
    bind[3].buffer_length = BUF_ENUM;           bind[3].length  = len_action;
    bind[4].buffer_type   = MYSQL_TYPE_STRING; bind[4].buffer = target_buf;
    bind[4].buffer_length = BUF_TARGET;         bind[4].length  = len_target;
    bind[5].buffer_type   = MYSQL_TYPE_TINY;   bind[5].buffer = &enabled_int;
    stmt.bind_result(bind);
}

std::vector<InfoRule> collect_rules(ScopedStmt& stmt, MYSQL_BIND* bind,
                                    int& id, char* match_buf, unsigned long* len_match,
                                    char* kw_buf,     unsigned long* len_kw,
                                    char* action_buf, unsigned long* len_action,
                                    char* target_buf, unsigned long* len_target,
                                    int& enabled_int) {
    std::vector<InfoRule> rules;
    while (stmt.fetch() == 0) {
        InfoRule r;
        fill_rule(r, id, match_buf, *len_match, kw_buf, *len_kw,
                  action_buf, *len_action, target_buf, *len_target, enabled_int);
        rules.push_back(std::move(r));
    }
    return rules;
}

}  // anonymous namespace

// ============================================================================
// list_all
// ============================================================================
std::optional<std::vector<InfoRule>> RuleRepo::list_all() {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, match_field, keyword, rule_action, target, "
                      "enabled FROM info_rules ORDER BY id")) return std::nullopt;
    if (!stmt.execute()) return std::nullopt;

    int    id = 0, enabled_int = 0;
    char   match_buf[BUF_ENUM] = {}, kw_buf[BUF_KEYWORD] = {};
    char   action_buf[BUF_ENUM] = {}, target_buf[BUF_TARGET] = {};
    unsigned long len_match = 0, len_kw = 0, len_action = 0, len_target = 0;

    MYSQL_BIND bind[6];
    bind_rule_result_columns(stmt, bind, id, match_buf, &len_match,
                             kw_buf, &len_kw, action_buf, &len_action,
                             target_buf, &len_target, enabled_int);

    return collect_rules(stmt, bind, id, match_buf, &len_match,
                         kw_buf, &len_kw, action_buf, &len_action,
                         target_buf, &len_target, enabled_int);
}

// ============================================================================
// list_enabled
// ============================================================================
std::optional<std::vector<InfoRule>> RuleRepo::list_enabled() {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, match_field, keyword, rule_action, target, "
                      "enabled FROM info_rules WHERE enabled = 1 ORDER BY id"))
        return std::nullopt;
    if (!stmt.execute()) return std::nullopt;

    int    id = 0, enabled_int = 0;
    char   match_buf[BUF_ENUM] = {}, kw_buf[BUF_KEYWORD] = {};
    char   action_buf[BUF_ENUM] = {}, target_buf[BUF_TARGET] = {};
    unsigned long len_match = 0, len_kw = 0, len_action = 0, len_target = 0;

    MYSQL_BIND bind[6];
    bind_rule_result_columns(stmt, bind, id, match_buf, &len_match,
                             kw_buf, &len_kw, action_buf, &len_action,
                             target_buf, &len_target, enabled_int);

    return collect_rules(stmt, bind, id, match_buf, &len_match,
                         kw_buf, &len_kw, action_buf, &len_action,
                         target_buf, &len_target, enabled_int);
}

// ============================================================================
// list_by_match_field
// ============================================================================
std::optional<std::vector<InfoRule>> RuleRepo::list_by_match_field(MatchField field) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, match_field, keyword, rule_action, target, "
                      "enabled FROM info_rules WHERE match_field = ? AND enabled = 1 ORDER BY id"))
        return std::nullopt;

    const char* field_str = match_field_to_str(field);
    char field_buf[BUF_ENUM] = {};
    strncpy(field_buf, field_str, BUF_ENUM - 1);
    unsigned long field_len = strlen(field_str);

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = field_buf;
    param[0].buffer_length = BUF_ENUM;           param[0].length  = &field_len;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    int    id = 0, enabled_int = 0;
    char   match_buf[BUF_ENUM] = {}, kw_buf[BUF_KEYWORD] = {};
    char   action_buf[BUF_ENUM] = {}, target_buf[BUF_TARGET] = {};
    unsigned long len_match = 0, len_kw = 0, len_action = 0, len_target = 0;

    MYSQL_BIND bind[6];
    bind_rule_result_columns(stmt, bind, id, match_buf, &len_match,
                             kw_buf, &len_kw, action_buf, &len_action,
                             target_buf, &len_target, enabled_int);

    return collect_rules(stmt, bind, id, match_buf, &len_match,
                         kw_buf, &len_kw, action_buf, &len_action,
                         target_buf, &len_target, enabled_int);
}

// ============================================================================
// get_by_id
// ============================================================================
std::optional<InfoRule> RuleRepo::get_by_id(int id_param) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, match_field, keyword, rule_action, target, "
                      "enabled FROM info_rules WHERE id = ?")) return std::nullopt;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &id_param;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    int    enabled_int = 0;
    char   match_buf[BUF_ENUM] = {}, kw_buf[BUF_KEYWORD] = {};
    char   action_buf[BUF_ENUM] = {}, target_buf[BUF_TARGET] = {};
    unsigned long len_match = 0, len_kw = 0, len_action = 0, len_target = 0;

    MYSQL_BIND bind[6];
    bind_rule_result_columns(stmt, bind, id_param, match_buf, &len_match,
                             kw_buf, &len_kw, action_buf, &len_action,
                             target_buf, &len_target, enabled_int);

    if (stmt.fetch() != 0) return std::nullopt;

    InfoRule r;
    fill_rule(r, id_param, match_buf, len_match, kw_buf, len_kw,
              action_buf, len_action, target_buf, len_target, enabled_int);
    return r;
}

// ============================================================================
// insert
// ============================================================================
std::optional<InfoRule> RuleRepo::insert(const InfoRule& rule) {
    ScopedStmt stmt;
    if (!stmt.prepare("INSERT INTO info_rules (match_field, keyword, "
                      "rule_action, target, enabled) VALUES (?, ?, ?, ?, ?)"))
        return std::nullopt;

    const char* mf_str = match_field_to_str(rule.match_field);
    const char* ra_str = rule_action_to_str(rule.rule_action);

    char match_buf[BUF_ENUM] = {}, kw_buf[BUF_KEYWORD] = {};
    char action_buf[BUF_ENUM] = {}, target_buf[BUF_TARGET] = {};

    strncpy(match_buf,  mf_str,               BUF_ENUM    - 1);
    strncpy(kw_buf,     rule.keyword.c_str(), BUF_KEYWORD - 1);
    strncpy(action_buf, ra_str,               BUF_ENUM    - 1);
    strncpy(target_buf, rule.target.c_str(),  BUF_TARGET  - 1);

    unsigned long len_match  = strlen(mf_str);
    unsigned long len_kw     = rule.keyword.length();
    unsigned long len_action = strlen(ra_str);
    unsigned long len_target = rule.target.length();
    int           enabled_int = rule.enabled ? 1 : 0;

    MYSQL_BIND param[5];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = match_buf;
    param[0].buffer_length = BUF_ENUM;           param[0].length  = &len_match;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = kw_buf;
    param[1].buffer_length = BUF_KEYWORD;        param[1].length  = &len_kw;
    param[2].buffer_type   = MYSQL_TYPE_STRING; param[2].buffer = action_buf;
    param[2].buffer_length = BUF_ENUM;           param[2].length  = &len_action;
    param[3].buffer_type   = MYSQL_TYPE_STRING; param[3].buffer = target_buf;
    param[3].buffer_length = BUF_TARGET;         param[3].length  = &len_target;
    param[4].buffer_type   = MYSQL_TYPE_TINY;   param[4].buffer = &enabled_int;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    InfoRule result = rule;
    result.id = static_cast<int>(stmt.last_insert_id());
    return result;
}

// ============================================================================
// update
// ============================================================================
bool RuleRepo::update(const InfoRule& rule) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_rules SET match_field=?, keyword=?, "
                      "rule_action=?, target=?, enabled=? WHERE id=?"))
        return false;

    int id_local = rule.id;

    const char* mf_str = match_field_to_str(rule.match_field);
    const char* ra_str = rule_action_to_str(rule.rule_action);

    char match_buf[BUF_ENUM] = {}, kw_buf[BUF_KEYWORD] = {};
    char action_buf[BUF_ENUM] = {}, target_buf[BUF_TARGET] = {};

    strncpy(match_buf,  mf_str,               BUF_ENUM    - 1);
    strncpy(kw_buf,     rule.keyword.c_str(), BUF_KEYWORD - 1);
    strncpy(action_buf, ra_str,               BUF_ENUM    - 1);
    strncpy(target_buf, rule.target.c_str(),  BUF_TARGET  - 1);

    unsigned long len_match  = strlen(mf_str);
    unsigned long len_kw     = rule.keyword.length();
    unsigned long len_action = strlen(ra_str);
    unsigned long len_target = rule.target.length();
    int           enabled_int = rule.enabled ? 1 : 0;

    MYSQL_BIND param[6];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = match_buf;
    param[0].buffer_length = BUF_ENUM;           param[0].length  = &len_match;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = kw_buf;
    param[1].buffer_length = BUF_KEYWORD;        param[1].length  = &len_kw;
    param[2].buffer_type   = MYSQL_TYPE_STRING; param[2].buffer = action_buf;
    param[2].buffer_length = BUF_ENUM;           param[2].length  = &len_action;
    param[3].buffer_type   = MYSQL_TYPE_STRING; param[3].buffer = target_buf;
    param[3].buffer_length = BUF_TARGET;         param[3].length  = &len_target;
    param[4].buffer_type   = MYSQL_TYPE_TINY;   param[4].buffer = &enabled_int;
    param[5].buffer_type   = MYSQL_TYPE_LONG;   param[5].buffer = &id_local;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// remove / set_enabled
// ============================================================================
bool RuleRepo::remove(int id) {
    ScopedStmt stmt;
    if (!stmt.prepare("DELETE FROM info_rules WHERE id = ?")) return false;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

bool RuleRepo::set_enabled(int id, bool enabled) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_rules SET enabled = ? WHERE id = ?")) return false;

    int en = enabled ? 1 : 0;
    MYSQL_BIND param[2];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_TINY; param[0].buffer = &en;
    param[1].buffer_type = MYSQL_TYPE_LONG; param[1].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

}  // namespace infostream
