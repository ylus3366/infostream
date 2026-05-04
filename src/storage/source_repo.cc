/*
 * source_repo.cc — 信息源数据访问对象实现
 *
 * 对应 info_sources 表, 全部使用 MySQL 预处理语句
 */

#include "infostream/storage/source_repo.h"
#include "infostream/storage/database.h"
#include "infostream/common/logger.h"

#include <cstring>

namespace infostream {

static constexpr size_t BUF_NAME     = 256;
static constexpr size_t BUF_URL      = 2049;
static constexpr size_t BUF_TAGS     = 501;
static constexpr size_t BUF_ENUM     = 11;
static constexpr size_t BUF_DATETIME = 20;

namespace {

/** 从已绑定的结果集中读取一行到 InfoSource */
void bind_row_to_source(MYSQL_BIND* /*bind*/, InfoSource& s,
                        const char* name_buf,    unsigned long len_name,
                        const char* url_buf,     unsigned long len_url,
                        const char* type_buf,    unsigned long len_type,
                        bool        null_type,
                        const char* tags_buf,    unsigned long len_tags,
                        const char* created_buf, unsigned long len_created,
                        const char* updated_buf, unsigned long len_updated) {
    s.name.assign(name_buf, len_name);
    s.url.assign(url_buf, len_url);
    s.source_type = null_type ? SourceType::RSS
                              : source_type_from_str(std::string(type_buf, len_type));
    s.tags.assign(tags_buf, len_tags);
    s.created_at.assign(created_buf, len_created);
    s.updated_at.assign(updated_buf, len_updated);
}

/** 绑定全部 9 个输出列 */
void bind_all_result_columns(ScopedStmt& stmt, MYSQL_BIND* bind,
                             int& id, char* name_buf, unsigned long* len_name,
                             char* url_buf,     unsigned long* len_url,
                             char* type_buf,    unsigned long* len_type,    bool* null_type,
                             int& fetch_int,    int& enabled_int,
                             char* tags_buf,    unsigned long* len_tags,
                             char* created_buf, unsigned long* len_created, bool* null_created,
                             char* updated_buf, unsigned long* len_updated, bool* null_updated) {
    memset(bind, 0, 9 * sizeof(MYSQL_BIND));
    bind[0].buffer_type   = MYSQL_TYPE_LONG;   bind[0].buffer = &id;
    bind[1].buffer_type   = MYSQL_TYPE_STRING; bind[1].buffer = name_buf;
    bind[1].buffer_length = BUF_NAME;           bind[1].length  = len_name;
    bind[2].buffer_type   = MYSQL_TYPE_STRING; bind[2].buffer = url_buf;
    bind[2].buffer_length = BUF_URL;            bind[2].length  = len_url;
    bind[3].buffer_type   = MYSQL_TYPE_STRING; bind[3].buffer = type_buf;
    bind[3].buffer_length = BUF_ENUM;           bind[3].length  = len_type;
    bind[3].is_null       = null_type;
    bind[4].buffer_type   = MYSQL_TYPE_LONG;   bind[4].buffer = &fetch_int;
    bind[5].buffer_type   = MYSQL_TYPE_TINY;   bind[5].buffer = &enabled_int;
    bind[6].buffer_type   = MYSQL_TYPE_STRING; bind[6].buffer = tags_buf;
    bind[6].buffer_length = BUF_TAGS;           bind[6].length  = len_tags;
    bind[7].buffer_type   = MYSQL_TYPE_STRING; bind[7].buffer = created_buf;
    bind[7].buffer_length = BUF_DATETIME;       bind[7].length  = len_created;
    bind[7].is_null       = null_created;
    bind[8].buffer_type   = MYSQL_TYPE_STRING; bind[8].buffer = updated_buf;
    bind[8].buffer_length = BUF_DATETIME;       bind[8].length  = len_updated;
    bind[8].is_null       = null_updated;
    stmt.bind_result(bind);
}

/** 从选中行构造 InfoSource 并加入结果集 */
void collect_sources(std::vector<InfoSource>& out,
                     int id, int fetch_int, int enabled_int,
                     char* name_buf, unsigned long len_name,
                     char* url_buf,  unsigned long len_url,
                     char* type_buf, unsigned long len_type,  bool null_type,
                     char* tags_buf, unsigned long len_tags,
                     char* created_buf, unsigned long len_created,
                     char* updated_buf, unsigned long len_updated) {
    InfoSource s;
    s.id             = id;
    s.fetch_interval = fetch_int;
    s.enabled        = (enabled_int != 0);
    bind_row_to_source(nullptr, s,
                       name_buf,    len_name,
                       url_buf,     len_url,
                       type_buf,    len_type,  null_type,
                       tags_buf,    len_tags,
                       created_buf, len_created,
                       updated_buf, len_updated);
    out.push_back(std::move(s));
}

}  // anonymous namespace

// ============================================================================
// 查询辅助宏 — 减少输出绑定的样板代码
// ============================================================================

#define SOURCE_REPO_PREPARE_QUERY(sql)        \
    ScopedStmt stmt;                           \
    if (!stmt.prepare(sql)) return std::nullopt; \
    int    id = 0, fetch_int = 0, enabled_int = 0;  \
    char   name_buf[BUF_NAME] = {}, url_buf[BUF_URL] = {}, type_buf[BUF_ENUM] = {}; \
    char   tags_buf[BUF_TAGS] = {}, created_buf[BUF_DATETIME] = {}, updated_buf[BUF_DATETIME] = {}; \
    unsigned long len_name = 0, len_url = 0, len_type = 0, len_tags = 0, len_created = 0, len_updated = 0; \
    bool null_type = 0, null_created = 0, null_updated = 0; \
    MYSQL_BIND bind[9]; \
    bind_all_result_columns(stmt, bind, id, name_buf, &len_name, url_buf, &len_url, \
                            type_buf, &len_type, &null_type, fetch_int, enabled_int, \
                            tags_buf, &len_tags, created_buf, &len_created, &null_created, \
                            updated_buf, &len_updated, &null_updated);

// ============================================================================
// list_all
// ============================================================================
std::optional<std::vector<InfoSource>> SourceRepo::list_all() {
    SOURCE_REPO_PREPARE_QUERY(
        "SELECT id, name, url, source_type, fetch_interval, "
        "enabled, tags, created_at, updated_at "
        "FROM info_sources ORDER BY id");

    if (!stmt.execute()) return std::nullopt;

    std::vector<InfoSource> sources;
    while (stmt.fetch() == 0) {
        collect_sources(sources, id, fetch_int, enabled_int,
                        name_buf, len_name, url_buf, len_url,
                        type_buf, len_type, null_type,
                        tags_buf, len_tags,
                        created_buf, len_created,
                        updated_buf, len_updated);
    }
    return sources;
}

// ============================================================================
// list_enabled
// ============================================================================
std::optional<std::vector<InfoSource>> SourceRepo::list_enabled() {
    SOURCE_REPO_PREPARE_QUERY(
        "SELECT id, name, url, source_type, fetch_interval, "
        "enabled, tags, created_at, updated_at "
        "FROM info_sources WHERE enabled = 1 ORDER BY id");

    if (!stmt.execute()) return std::nullopt;

    std::vector<InfoSource> sources;
    while (stmt.fetch() == 0) {
        collect_sources(sources, id, fetch_int, enabled_int,
                        name_buf, len_name, url_buf, len_url,
                        type_buf, len_type, null_type,
                        tags_buf, len_tags,
                        created_buf, len_created,
                        updated_buf, len_updated);
    }
    return sources;
}

// ============================================================================
// get_by_id
// ============================================================================
std::optional<InfoSource> SourceRepo::get_by_id(int id_param) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, name, url, source_type, fetch_interval, "
                      "enabled, tags, created_at, updated_at "
                      "FROM info_sources WHERE id = ?")) return std::nullopt;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer      = &id_param;
    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    // 绑定结果列
    int    id = 0, fetch_int = 0, enabled_int = 0;
    char   name_buf[BUF_NAME] = {}, url_buf[BUF_URL] = {}, type_buf[BUF_ENUM] = {};
    char   tags_buf[BUF_TAGS] = {}, created_buf[BUF_DATETIME] = {}, updated_buf[BUF_DATETIME] = {};
    unsigned long len_name = 0, len_url = 0, len_type = 0, len_tags = 0, len_created = 0, len_updated = 0;
    bool null_type = 0, null_created = 0, null_updated = 0;
    MYSQL_BIND bind[9];
    bind_all_result_columns(stmt, bind, id, name_buf, &len_name, url_buf, &len_url,
                            type_buf, &len_type, &null_type, fetch_int, enabled_int,
                            tags_buf, &len_tags, created_buf, &len_created, &null_created,
                            updated_buf, &len_updated, &null_updated);

    if (stmt.fetch() != 0) return std::nullopt;

    InfoSource s;
    s.id = id; s.fetch_interval = fetch_int; s.enabled = (enabled_int != 0);
    bind_row_to_source(nullptr, s,
                       name_buf, len_name, url_buf, len_url,
                       type_buf, len_type, null_type,
                       tags_buf, len_tags,
                       created_buf, len_created,
                       updated_buf, len_updated);
    return s;
}

// ============================================================================
// search_by_name
// ============================================================================
std::optional<std::vector<InfoSource>> SourceRepo::search_by_name(const std::string& keyword) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, name, url, source_type, fetch_interval, "
                      "enabled, tags, created_at, updated_at "
                      "FROM info_sources WHERE name LIKE CONCAT('%',?,'%') ORDER BY id")) {
        return std::nullopt;
    }

    char kw_buf[BUF_NAME] = {};
    strncpy(kw_buf, keyword.c_str(), BUF_NAME - 1);
    unsigned long kw_len = keyword.length();

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING;
    param[0].buffer        = kw_buf;
    param[0].buffer_length = BUF_NAME;
    param[0].length        = &kw_len;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    int    id = 0, fetch_int = 0, enabled_int = 0;
    char   name_buf[BUF_NAME] = {}, url_buf[BUF_URL] = {}, type_buf[BUF_ENUM] = {};
    char   tags_buf[BUF_TAGS] = {}, created_buf[BUF_DATETIME] = {}, updated_buf[BUF_DATETIME] = {};
    unsigned long len_name = 0, len_url = 0, len_type = 0, len_tags = 0, len_created = 0, len_updated = 0;
    bool null_type = 0, null_created = 0, null_updated = 0;
    MYSQL_BIND bind[9];
    bind_all_result_columns(stmt, bind, id, name_buf, &len_name, url_buf, &len_url,
                            type_buf, &len_type, &null_type, fetch_int, enabled_int,
                            tags_buf, &len_tags, created_buf, &len_created, &null_created,
                            updated_buf, &len_updated, &null_updated);

    std::vector<InfoSource> sources;
    while (stmt.fetch() == 0) {
        collect_sources(sources, id, fetch_int, enabled_int,
                        name_buf, len_name, url_buf, len_url,
                        type_buf, len_type, null_type,
                        tags_buf, len_tags,
                        created_buf, len_created,
                        updated_buf, len_updated);
    }
    return sources;
}

// ============================================================================
// insert
// ============================================================================
std::optional<InfoSource> SourceRepo::insert(const InfoSource& source) {
    ScopedStmt stmt;
    if (!stmt.prepare("INSERT INTO info_sources (name, url, source_type, "
                      "fetch_interval, enabled, tags) VALUES (?, ?, ?, ?, ?, ?)")) {
        return std::nullopt;
    }

    char name_buf[BUF_NAME] = {}, url_buf[BUF_URL] = {}, type_buf[BUF_ENUM] = {}, tags_buf[BUF_TAGS] = {};
    const char* type_str = source_type_to_str(source.source_type);
    strncpy(name_buf, source.name.c_str(), BUF_NAME - 1);
    strncpy(url_buf,  source.url.c_str(),  BUF_URL  - 1);
    strncpy(type_buf, type_str,            BUF_ENUM - 1);
    strncpy(tags_buf, source.tags.c_str(), BUF_TAGS - 1);

    unsigned long len_name = source.name.length();
    unsigned long len_url  = source.url.length();
    unsigned long len_type = strlen(type_str);
    unsigned long len_tags = source.tags.length();
    int           enabled_int = source.enabled ? 1 : 0;
    int           fetch_local = source.fetch_interval;

    MYSQL_BIND param[6];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = name_buf;
    param[0].buffer_length = BUF_NAME;           param[0].length  = &len_name;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = url_buf;
    param[1].buffer_length = BUF_URL;            param[1].length  = &len_url;
    param[2].buffer_type   = MYSQL_TYPE_STRING; param[2].buffer = type_buf;
    param[2].buffer_length = BUF_ENUM;           param[2].length  = &len_type;
    param[3].buffer_type   = MYSQL_TYPE_LONG;   param[3].buffer = &fetch_local;
    param[4].buffer_type   = MYSQL_TYPE_TINY;   param[4].buffer = &enabled_int;
    param[5].buffer_type   = MYSQL_TYPE_STRING; param[5].buffer = tags_buf;
    param[5].buffer_length = BUF_TAGS;           param[5].length  = &len_tags;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    InfoSource result = source;
    result.id = static_cast<int>(stmt.last_insert_id());
    return result;
}

// ============================================================================
// update
// ============================================================================
bool SourceRepo::update(const InfoSource& source) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_sources SET name=?, url=?, source_type=?, "
                      "fetch_interval=?, enabled=?, tags=? WHERE id=?")) return false;

    char name_buf[BUF_NAME] = {}, url_buf[BUF_URL] = {}, type_buf[BUF_ENUM] = {}, tags_buf[BUF_TAGS] = {};
    const char* type_str = source_type_to_str(source.source_type);
    strncpy(name_buf, source.name.c_str(), BUF_NAME - 1);
    strncpy(url_buf,  source.url.c_str(),  BUF_URL  - 1);
    strncpy(type_buf, type_str,            BUF_ENUM - 1);
    strncpy(tags_buf, source.tags.c_str(), BUF_TAGS - 1);

    unsigned long len_name = source.name.length();
    unsigned long len_url  = source.url.length();
    unsigned long len_type = strlen(type_str);
    unsigned long len_tags = source.tags.length();
    int           enabled_int = source.enabled ? 1 : 0;
    int           fetch_local = source.fetch_interval;
    int           id_local    = source.id;

    MYSQL_BIND param[7];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = name_buf;
    param[0].buffer_length = BUF_NAME;           param[0].length  = &len_name;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = url_buf;
    param[1].buffer_length = BUF_URL;            param[1].length  = &len_url;
    param[2].buffer_type   = MYSQL_TYPE_STRING; param[2].buffer = type_buf;
    param[2].buffer_length = BUF_ENUM;           param[2].length  = &len_type;
    param[3].buffer_type   = MYSQL_TYPE_LONG;   param[3].buffer = &fetch_local;
    param[4].buffer_type   = MYSQL_TYPE_TINY;   param[4].buffer = &enabled_int;
    param[5].buffer_type   = MYSQL_TYPE_STRING; param[5].buffer = tags_buf;
    param[5].buffer_length = BUF_TAGS;           param[5].length  = &len_tags;
    param[6].buffer_type   = MYSQL_TYPE_LONG;   param[6].buffer = &id_local;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// remove
// ============================================================================
bool SourceRepo::remove(int id) {
    ScopedStmt stmt;
    if (!stmt.prepare("DELETE FROM info_sources WHERE id = ?")) return false;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer      = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// set_enabled
// ============================================================================
bool SourceRepo::set_enabled(int id, bool enabled) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_sources SET enabled = ? WHERE id = ?")) return false;

    int en = enabled ? 1 : 0;
    MYSQL_BIND param[2];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_TINY; param[0].buffer = &en;
    param[1].buffer_type = MYSQL_TYPE_LONG; param[1].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// exists
// ============================================================================
bool SourceRepo::exists(int id) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT COUNT(*) FROM info_sources WHERE id = ?")) return false;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &id;
    if (!stmt.bind_param(param) || !stmt.execute()) return false;

    int cnt = 0;
    MYSQL_BIND bind[1];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &cnt;
    if (!stmt.bind_result(bind)) return false;

    return stmt.fetch() == 0 && cnt > 0;
}

// ============================================================================
// count
// ============================================================================
int SourceRepo::count() {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT COUNT(*) FROM info_sources")) return 0;
    if (!stmt.execute()) return 0;

    int cnt = 0;
    MYSQL_BIND bind[1];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &cnt;
    if (!stmt.bind_result(bind)) return 0;

    return (stmt.fetch() == 0) ? cnt : 0;
}

}  // namespace infostream
