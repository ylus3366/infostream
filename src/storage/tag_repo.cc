/*
 * tag_repo.cc — 标签定义数据访问对象实现
 *
 * 对应 info_tags 表, 全部使用 MySQL 预处理语句
 */

#include "infostream/storage/tag_repo.h"
#include "infostream/storage/database.h"

#include <cstring>

namespace infostream {

static constexpr size_t BUF_NAME  = 101;
static constexpr size_t BUF_COLOR = 8;

// ============================================================================
// list_all
// ============================================================================
std::optional<std::vector<InfoTag>> TagRepo::list_all() {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, name, color FROM info_tags ORDER BY id"))
        return std::nullopt;
    if (!stmt.execute()) return std::nullopt;

    int    id = 0;
    char   name_buf[BUF_NAME] = {}, color_buf[BUF_COLOR] = {};
    unsigned long len_name = 0, len_color = 0;

    MYSQL_BIND bind[3];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type   = MYSQL_TYPE_LONG;   bind[0].buffer = &id;
    bind[1].buffer_type   = MYSQL_TYPE_STRING; bind[1].buffer = name_buf;
    bind[1].buffer_length = BUF_NAME;           bind[1].length  = &len_name;
    bind[2].buffer_type   = MYSQL_TYPE_STRING; bind[2].buffer = color_buf;
    bind[2].buffer_length = BUF_COLOR;          bind[2].length  = &len_color;

    if (!stmt.bind_result(bind)) return std::nullopt;

    std::vector<InfoTag> tags;
    while (stmt.fetch() == 0) {
        InfoTag t;
        t.id = id;
        t.name.assign(name_buf, len_name);
        t.color.assign(color_buf, len_color);
        tags.push_back(std::move(t));
    }
    return tags;
}

// ============================================================================
// get_by_id
// ============================================================================
std::optional<InfoTag> TagRepo::get_by_id(int id_param) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, name, color FROM info_tags WHERE id = ?"))
        return std::nullopt;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &id_param;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    char   name_buf[BUF_NAME] = {}, color_buf[BUF_COLOR] = {};
    unsigned long len_name = 0, len_color = 0;

    MYSQL_BIND bind[3];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type   = MYSQL_TYPE_LONG;   bind[0].buffer = &id_param;
    bind[1].buffer_type   = MYSQL_TYPE_STRING; bind[1].buffer = name_buf;
    bind[1].buffer_length = BUF_NAME;           bind[1].length  = &len_name;
    bind[2].buffer_type   = MYSQL_TYPE_STRING; bind[2].buffer = color_buf;
    bind[2].buffer_length = BUF_COLOR;          bind[2].length  = &len_color;

    if (!stmt.bind_result(bind)) return std::nullopt;
    if (stmt.fetch() != 0) return std::nullopt;

    InfoTag t;
    t.id = id_param;
    t.name.assign(name_buf, len_name);
    t.color.assign(color_buf, len_color);
    return t;
}

// ============================================================================
// get_by_name
// ============================================================================
std::optional<InfoTag> TagRepo::get_by_name(const std::string& name) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, name, color FROM info_tags WHERE name = ?"))
        return std::nullopt;

    char name_param[BUF_NAME] = {};
    strncpy(name_param, name.c_str(), BUF_NAME - 1);
    unsigned long name_len = name.length();

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = name_param;
    param[0].buffer_length = BUF_NAME;           param[0].length  = &name_len;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    int    db_id = 0;
    char   name_buf[BUF_NAME] = {}, color_buf[BUF_COLOR] = {};
    unsigned long len_name = 0, len_color = 0;

    MYSQL_BIND bind[3];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type   = MYSQL_TYPE_LONG;   bind[0].buffer = &db_id;
    bind[1].buffer_type   = MYSQL_TYPE_STRING; bind[1].buffer = name_buf;
    bind[1].buffer_length = BUF_NAME;           bind[1].length  = &len_name;
    bind[2].buffer_type   = MYSQL_TYPE_STRING; bind[2].buffer = color_buf;
    bind[2].buffer_length = BUF_COLOR;          bind[2].length  = &len_color;

    if (!stmt.bind_result(bind)) return std::nullopt;
    if (stmt.fetch() != 0) return std::nullopt;

    InfoTag t;
    t.id = db_id;
    t.name.assign(name_buf, len_name);
    t.color.assign(color_buf, len_color);
    return t;
}

// ============================================================================
// insert
// ============================================================================
std::optional<InfoTag> TagRepo::insert(const InfoTag& tag) {
    ScopedStmt stmt;
    if (!stmt.prepare("INSERT INTO info_tags (name, color) VALUES (?, ?)"))
        return std::nullopt;

    char name_buf[BUF_NAME] = {}, color_buf[BUF_COLOR] = {};
    strncpy(name_buf,  tag.name.c_str(),  BUF_NAME  - 1);
    strncpy(color_buf, tag.color.c_str(), BUF_COLOR - 1);

    unsigned long len_name  = tag.name.length();
    unsigned long len_color = tag.color.length();

    MYSQL_BIND param[2];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = name_buf;
    param[0].buffer_length = BUF_NAME;           param[0].length  = &len_name;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = color_buf;
    param[1].buffer_length = BUF_COLOR;          param[1].length  = &len_color;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    InfoTag result = tag;
    result.id = static_cast<int>(stmt.last_insert_id());
    return result;
}

// ============================================================================
// update
// ============================================================================
bool TagRepo::update(const InfoTag& tag) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_tags SET name=?, color=? WHERE id=?"))
        return false;

    int id_local = tag.id;

    char name_buf[BUF_NAME] = {}, color_buf[BUF_COLOR] = {};
    strncpy(name_buf,  tag.name.c_str(),  BUF_NAME  - 1);
    strncpy(color_buf, tag.color.c_str(), BUF_COLOR - 1);

    unsigned long len_name  = tag.name.length();
    unsigned long len_color = tag.color.length();

    MYSQL_BIND param[3];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = name_buf;
    param[0].buffer_length = BUF_NAME;           param[0].length  = &len_name;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = color_buf;
    param[1].buffer_length = BUF_COLOR;          param[1].length  = &len_color;
    param[2].buffer_type   = MYSQL_TYPE_LONG;   param[2].buffer = &id_local;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// remove
// ============================================================================
bool TagRepo::remove(int id) {
    ScopedStmt stmt;
    if (!stmt.prepare("DELETE FROM info_tags WHERE id = ?")) return false;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// exists_by_name
// ============================================================================
bool TagRepo::exists_by_name(const std::string& name) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT COUNT(*) FROM info_tags WHERE name = ?")) return false;

    char name_buf[BUF_NAME] = {};
    strncpy(name_buf, name.c_str(), BUF_NAME - 1);
    unsigned long name_len = name.length();

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = name_buf;
    param[0].buffer_length = BUF_NAME;           param[0].length  = &name_len;

    if (!stmt.bind_param(param) || !stmt.execute()) return false;

    int cnt = 0;
    MYSQL_BIND bind[1];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &cnt;
    if (!stmt.bind_result(bind)) return false;

    return stmt.fetch() == 0 && cnt > 0;
}

}  // namespace infostream
