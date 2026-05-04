/*
 * item_repo.cc — 抓取条目数据访问对象实现
 *
 * 对应 info_items 表, 全部使用 MySQL 预处理语句
 */

#include "infostream/storage/item_repo.h"
#include "infostream/storage/database.h"
#include "infostream/common/logger.h"

#include <cstring>
#include <sstream>

namespace infostream {

static constexpr size_t BUF_TITLE    = 501;
static constexpr size_t BUF_URL      = 2049;
static constexpr size_t BUF_SUMMARY  = 1001;
static constexpr size_t BUF_TEXT     = 65536;
static constexpr size_t BUF_AUTHOR   = 201;
static constexpr size_t BUF_TAGS     = 501;
static constexpr size_t BUF_DATETIME = 20;

namespace {

/** 绑定 InfoItem 的 12 个输出列 */
void bind_item_result_columns(ScopedStmt& stmt, MYSQL_BIND* bind,
                              int& db_id, int& src_id,
                              char* title_buf,     unsigned long* len_title,
                              char* url_buf,       unsigned long* len_url,
                              char* summary_buf,   unsigned long* len_summary,
                              char* content_buf,   unsigned long* len_content,   bool* null_content,
                              char* author_buf,    unsigned long* len_author,
                              char* published_buf, unsigned long* len_published, bool* null_published,
                              char* fetched_buf,   unsigned long* len_fetched,
                              int& is_read_int,    int& is_starred_int,
                              char* tags_buf,      unsigned long* len_tags) {
    memset(bind, 0, 12 * sizeof(MYSQL_BIND));
    bind[0].buffer_type   = MYSQL_TYPE_LONG;   bind[0].buffer  = &db_id;
    bind[1].buffer_type   = MYSQL_TYPE_LONG;   bind[1].buffer  = &src_id;
    bind[2].buffer_type   = MYSQL_TYPE_STRING; bind[2].buffer  = title_buf;
    bind[2].buffer_length = BUF_TITLE;          bind[2].length   = len_title;
    bind[3].buffer_type   = MYSQL_TYPE_STRING; bind[3].buffer  = url_buf;
    bind[3].buffer_length = BUF_URL;            bind[3].length   = len_url;
    bind[4].buffer_type   = MYSQL_TYPE_STRING; bind[4].buffer  = summary_buf;
    bind[4].buffer_length = BUF_SUMMARY;        bind[4].length   = len_summary;
    bind[5].buffer_type   = MYSQL_TYPE_STRING; bind[5].buffer  = content_buf;
    bind[5].buffer_length = BUF_TEXT;           bind[5].length   = len_content;
    bind[5].is_null       = null_content;
    bind[6].buffer_type   = MYSQL_TYPE_STRING; bind[6].buffer  = author_buf;
    bind[6].buffer_length = BUF_AUTHOR;         bind[6].length   = len_author;
    bind[7].buffer_type   = MYSQL_TYPE_STRING; bind[7].buffer  = published_buf;
    bind[7].buffer_length = BUF_DATETIME;       bind[7].length   = len_published;
    bind[7].is_null       = null_published;
    bind[8].buffer_type   = MYSQL_TYPE_STRING; bind[8].buffer  = fetched_buf;
    bind[8].buffer_length = BUF_DATETIME;       bind[8].length   = len_fetched;
    bind[9].buffer_type   = MYSQL_TYPE_TINY;   bind[9].buffer  = &is_read_int;
    bind[10].buffer_type  = MYSQL_TYPE_TINY;   bind[10].buffer = &is_starred_int;
    bind[11].buffer_type  = MYSQL_TYPE_STRING; bind[11].buffer = tags_buf;
    bind[11].buffer_length = BUF_TAGS;          bind[11].length  = len_tags;
    stmt.bind_result(bind);
}

/** 从选中行构造 InfoItem */
void fill_item(InfoItem& item, int db_id, int src_id,
               const char* title_buf,     unsigned long len_title,
               const char* url_buf,       unsigned long len_url,
               const char* summary_buf,   unsigned long len_summary,
               const char* content_buf,   unsigned long len_content,   bool null_content,
               const char* author_buf,    unsigned long len_author,
               const char* published_buf, unsigned long len_published, bool null_published,
               const char* fetched_buf,   unsigned long len_fetched,
               int is_read_int, int is_starred_int,
               const char* tags_buf,      unsigned long len_tags) {
    item.id        = db_id;
    item.source_id = src_id;
    item.title.assign(title_buf, len_title);
    item.url.assign(url_buf, len_url);
    item.summary.assign(summary_buf, len_summary);
    item.content   = null_content ? "" : std::string(content_buf, len_content);
    item.author.assign(author_buf, len_author);
    item.published = null_published ? std::nullopt
                                    : std::make_optional(std::string(published_buf, len_published));
    item.fetched_at.assign(fetched_buf, len_fetched);
    item.is_read    = (is_read_int != 0);
    item.is_starred = (is_starred_int != 0);
    item.tags.assign(tags_buf, len_tags);
}

}  // anonymous namespace

// ============================================================================
// list — 分页查询(支持多条件过滤)
// ============================================================================
std::optional<std::vector<InfoItem>> ItemRepo::list(int page, int page_size,
                                                     const ItemFilter& filter) {
    // 动态构建 WHERE 子句
    std::ostringstream sql;
    sql << "SELECT id, source_id, title, url, summary, content, author, "
           "published, fetched_at, is_read, is_starred, tags "
           "FROM info_items WHERE 1=1";

    if (filter.source_id.has_value())  sql << " AND source_id = ?";
    if (filter.is_read.has_value())    sql << " AND is_read = ?";
    if (filter.is_starred.has_value()) sql << " AND is_starred = ?";
    if (!filter.keyword.empty())       sql << " AND title LIKE CONCAT('%',?,'%')";
    if (!filter.tags.empty())          sql << " AND FIND_IN_SET(?, tags) > 0";

    sql << " ORDER BY fetched_at DESC LIMIT ? OFFSET ?";

    ScopedStmt stmt;
    if (!stmt.prepare(sql.str())) return std::nullopt;

    // --- 绑定输入参数 ---
    int param_idx = 0;
    int src_id_val = 0, read_val = 0, starred_val = 0;
    char kw_buf[BUF_TITLE] = {}, tag_buf[BUF_TAGS] = {};
    unsigned long kw_len = 0, tag_len = 0;

    MYSQL_BIND param[7];
    memset(param, 0, sizeof(param));

    if (filter.source_id.has_value()) {
        src_id_val = *filter.source_id;
        param[param_idx].buffer_type = MYSQL_TYPE_LONG;
        param[param_idx].buffer      = &src_id_val;
        param_idx++;
    }
    if (filter.is_read.has_value()) {
        read_val = *filter.is_read ? 1 : 0;
        param[param_idx].buffer_type = MYSQL_TYPE_TINY;
        param[param_idx].buffer      = &read_val;
        param_idx++;
    }
    if (filter.is_starred.has_value()) {
        starred_val = *filter.is_starred ? 1 : 0;
        param[param_idx].buffer_type = MYSQL_TYPE_TINY;
        param[param_idx].buffer      = &starred_val;
        param_idx++;
    }
    if (!filter.keyword.empty()) {
        strncpy(kw_buf, filter.keyword.c_str(), BUF_TITLE - 1);
        kw_len = filter.keyword.length();
        param[param_idx].buffer_type   = MYSQL_TYPE_STRING;
        param[param_idx].buffer        = kw_buf;
        param[param_idx].buffer_length = BUF_TITLE;
        param[param_idx].length        = &kw_len;
        param_idx++;
    }
    if (!filter.tags.empty()) {
        strncpy(tag_buf, filter.tags.c_str(), BUF_TAGS - 1);
        tag_len = filter.tags.length();
        param[param_idx].buffer_type   = MYSQL_TYPE_STRING;
        param[param_idx].buffer        = tag_buf;
        param[param_idx].buffer_length = BUF_TAGS;
        param[param_idx].length        = &tag_len;
        param_idx++;
    }

    int offset = (page - 1) * page_size;
    param[param_idx].buffer_type = MYSQL_TYPE_LONG; param[param_idx].buffer = &page_size; param_idx++;
    param[param_idx].buffer_type = MYSQL_TYPE_LONG; param[param_idx].buffer = &offset;    param_idx++;

    if (param_idx > 0 && !stmt.bind_param(param)) return std::nullopt;
    if (!stmt.execute()) return std::nullopt;

    // --- 绑定输出 ---
    int    db_id = 0, src_id = 0, is_read_int = 0, is_starred_int = 0;
    char   title_buf[BUF_TITLE] = {}, url_buf[BUF_URL] = {}, summary_buf[BUF_SUMMARY] = {};
    char   content_buf[BUF_TEXT] = {}, author_buf[BUF_AUTHOR] = {};
    char   published_buf[BUF_DATETIME] = {}, fetched_buf[BUF_DATETIME] = {};
    char   tags_buf[BUF_TAGS] = {};
    unsigned long len_title = 0, len_url = 0, len_summary = 0, len_content = 0;
    unsigned long len_author = 0, len_published = 0, len_fetched = 0, len_tags = 0;
    bool null_content = 0, null_published = 0;

    MYSQL_BIND bind[12];
    bind_item_result_columns(stmt, bind, db_id, src_id,
                             title_buf, &len_title, url_buf, &len_url,
                             summary_buf, &len_summary,
                             content_buf, &len_content, &null_content,
                             author_buf, &len_author,
                             published_buf, &len_published, &null_published,
                             fetched_buf, &len_fetched,
                             is_read_int, is_starred_int,
                             tags_buf, &len_tags);

    std::vector<InfoItem> items;
    while (stmt.fetch() == 0) {
        InfoItem item;
        fill_item(item, db_id, src_id, title_buf, len_title, url_buf, len_url,
                  summary_buf, len_summary, content_buf, len_content, null_content,
                  author_buf, len_author, published_buf, len_published, null_published,
                  fetched_buf, len_fetched, is_read_int, is_starred_int, tags_buf, len_tags);
        items.push_back(std::move(item));
    }
    return items;
}

// ============================================================================
// get_by_id
// ============================================================================
std::optional<InfoItem> ItemRepo::get_by_id(int id_param) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, source_id, title, url, summary, content, "
                      "author, published, fetched_at, is_read, is_starred, tags "
                      "FROM info_items WHERE id = ?")) return std::nullopt;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &id_param;
    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    int    db_id = 0, src_id = 0, is_read_int = 0, is_starred_int = 0;
    char   title_buf[BUF_TITLE] = {}, url_buf[BUF_URL] = {}, summary_buf[BUF_SUMMARY] = {};
    char   content_buf[BUF_TEXT] = {}, author_buf[BUF_AUTHOR] = {};
    char   published_buf[BUF_DATETIME] = {}, fetched_buf[BUF_DATETIME] = {};
    char   tags_buf[BUF_TAGS] = {};
    unsigned long len_title = 0, len_url = 0, len_summary = 0, len_content = 0;
    unsigned long len_author = 0, len_published = 0, len_fetched = 0, len_tags = 0;
    bool null_content = 0, null_published = 0;

    MYSQL_BIND bind[12];
    bind_item_result_columns(stmt, bind, db_id, src_id,
                             title_buf, &len_title, url_buf, &len_url,
                             summary_buf, &len_summary,
                             content_buf, &len_content, &null_content,
                             author_buf, &len_author,
                             published_buf, &len_published, &null_published,
                             fetched_buf, &len_fetched,
                             is_read_int, is_starred_int,
                             tags_buf, &len_tags);

    if (stmt.fetch() != 0) return std::nullopt;

    InfoItem item;
    fill_item(item, db_id, src_id, title_buf, len_title, url_buf, len_url,
              summary_buf, len_summary, content_buf, len_content, null_content,
              author_buf, len_author, published_buf, len_published, null_published,
              fetched_buf, len_fetched, is_read_int, is_starred_int, tags_buf, len_tags);
    return item;
}

// ============================================================================
// list_by_source
// ============================================================================
std::optional<std::vector<InfoItem>> ItemRepo::list_by_source(int source_id) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT id, source_id, title, url, summary, content, "
                      "author, published, fetched_at, is_read, is_starred, tags "
                      "FROM info_items WHERE source_id = ? ORDER BY fetched_at DESC")) {
        return std::nullopt;
    }

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &source_id;
    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    int    db_id = 0, src_id = 0, is_read_int = 0, is_starred_int = 0;
    char   title_buf[BUF_TITLE] = {}, url_buf[BUF_URL] = {}, summary_buf[BUF_SUMMARY] = {};
    char   content_buf[BUF_TEXT] = {}, author_buf[BUF_AUTHOR] = {};
    char   published_buf[BUF_DATETIME] = {}, fetched_buf[BUF_DATETIME] = {};
    char   tags_buf[BUF_TAGS] = {};
    unsigned long len_title = 0, len_url = 0, len_summary = 0, len_content = 0;
    unsigned long len_author = 0, len_published = 0, len_fetched = 0, len_tags = 0;
    bool null_content = 0, null_published = 0;

    MYSQL_BIND bind[12];
    bind_item_result_columns(stmt, bind, db_id, src_id,
                             title_buf, &len_title, url_buf, &len_url,
                             summary_buf, &len_summary,
                             content_buf, &len_content, &null_content,
                             author_buf, &len_author,
                             published_buf, &len_published, &null_published,
                             fetched_buf, &len_fetched,
                             is_read_int, is_starred_int,
                             tags_buf, &len_tags);

    std::vector<InfoItem> items;
    while (stmt.fetch() == 0) {
        InfoItem item;
        fill_item(item, db_id, src_id, title_buf, len_title, url_buf, len_url,
                  summary_buf, len_summary, content_buf, len_content, null_content,
                  author_buf, len_author, published_buf, len_published, null_published,
                  fetched_buf, len_fetched, is_read_int, is_starred_int, tags_buf, len_tags);
        items.push_back(std::move(item));
    }
    return items;
}

// ============================================================================
// insert
// ============================================================================
std::optional<InfoItem> ItemRepo::insert(const InfoItem& item) {
    ScopedStmt stmt;
    if (!stmt.prepare("INSERT INTO info_items (source_id, title, url, summary, "
                      "content, author, published, is_read, is_starred, tags) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)")) return std::nullopt;

    char title_buf[BUF_TITLE] = {}, url_buf[BUF_URL] = {}, summary_buf[BUF_SUMMARY] = {};
    char content_buf[BUF_TEXT] = {}, author_buf[BUF_AUTHOR] = {}, pub_buf[BUF_DATETIME] = {};
    char tags_buf[BUF_TAGS] = {};

    strncpy(title_buf,   item.title.c_str(),   BUF_TITLE   - 1);
    strncpy(url_buf,     item.url.c_str(),     BUF_URL     - 1);
    strncpy(summary_buf, item.summary.c_str(), BUF_SUMMARY - 1);
    strncpy(content_buf, item.content.c_str(), BUF_TEXT    - 1);
    strncpy(author_buf,  item.author.c_str(),  BUF_AUTHOR  - 1);
    strncpy(tags_buf,    item.tags.c_str(),    BUF_TAGS    - 1);

    unsigned long len_title   = item.title.length();
    unsigned long len_url     = item.url.length();
    unsigned long len_summary = item.summary.length();
    unsigned long len_content = item.content.length();
    unsigned long len_author  = item.author.length();
    unsigned long len_tags    = item.tags.length();
    unsigned long len_pub     = 0;

    int      is_read_int    = item.is_read ? 1 : 0;
    int      is_starred_int = item.is_starred ? 1 : 0;
    int      src_id_local   = item.source_id;
    bool     null_published = !item.published.has_value();

    if (item.published.has_value()) {
        strncpy(pub_buf, item.published->c_str(), BUF_DATETIME - 1);
        len_pub = item.published->length();
    }

    MYSQL_BIND param[10];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_LONG;   param[0].buffer = &src_id_local;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = title_buf;
    param[1].buffer_length = BUF_TITLE;          param[1].length  = &len_title;
    param[2].buffer_type   = MYSQL_TYPE_STRING; param[2].buffer = url_buf;
    param[2].buffer_length = BUF_URL;            param[2].length  = &len_url;
    param[3].buffer_type   = MYSQL_TYPE_STRING; param[3].buffer = summary_buf;
    param[3].buffer_length = BUF_SUMMARY;        param[3].length  = &len_summary;
    param[4].buffer_type   = MYSQL_TYPE_STRING; param[4].buffer = content_buf;
    param[4].buffer_length = BUF_TEXT;           param[4].length  = &len_content;
    param[5].buffer_type   = MYSQL_TYPE_STRING; param[5].buffer = author_buf;
    param[5].buffer_length = BUF_AUTHOR;         param[5].length  = &len_author;
    param[6].buffer_type   = MYSQL_TYPE_STRING; param[6].buffer = pub_buf;
    param[6].buffer_length = BUF_DATETIME;       param[6].length  = &len_pub;
    param[6].is_null       = &null_published;
    param[7].buffer_type   = MYSQL_TYPE_TINY;   param[7].buffer = &is_read_int;
    param[8].buffer_type   = MYSQL_TYPE_TINY;   param[8].buffer = &is_starred_int;
    param[9].buffer_type   = MYSQL_TYPE_STRING; param[9].buffer = tags_buf;
    param[9].buffer_length = BUF_TAGS;           param[9].length  = &len_tags;

    if (!stmt.bind_param(param) || !stmt.execute()) return std::nullopt;

    InfoItem result = item;
    result.id = static_cast<int>(stmt.last_insert_id());
    return result;
}

// ============================================================================
// insert_batch
// ============================================================================
int ItemRepo::insert_batch(const std::vector<InfoItem>& items) {
    if (items.empty()) return 0;

    Database& db = Database::instance();
    if (!db.begin_transaction()) return 0;

    int inserted = 0;
    for (const auto& item : items) {
        auto result = insert(item);
        if (result.has_value()) {
            inserted++;
        } else {
            LOG_WARN("insert_batch: skip duplicate or invalid item: " + item.url);
        }
    }

    if (!db.commit()) {
        LOG_ERROR("insert_batch: commit failed, rolling back");
        db.rollback();
        return 0;
    }
    return inserted;
}

// ============================================================================
// update
// ============================================================================
bool ItemRepo::update(const InfoItem& item) {
    int id_local = item.id;

    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_items SET title=?, url=?, summary=?, "
                      "content=?, author=?, published=?, is_read=?, "
                      "is_starred=?, tags=? WHERE id=?")) return false;

    char title_buf[BUF_TITLE] = {}, url_buf[BUF_URL] = {}, summary_buf[BUF_SUMMARY] = {};
    char content_buf[BUF_TEXT] = {}, author_buf[BUF_AUTHOR] = {}, pub_buf[BUF_DATETIME] = {};
    char tags_buf[BUF_TAGS] = {};

    strncpy(title_buf,   item.title.c_str(),   BUF_TITLE   - 1);
    strncpy(url_buf,     item.url.c_str(),     BUF_URL     - 1);
    strncpy(summary_buf, item.summary.c_str(), BUF_SUMMARY - 1);
    strncpy(content_buf, item.content.c_str(), BUF_TEXT    - 1);
    strncpy(author_buf,  item.author.c_str(),  BUF_AUTHOR  - 1);
    strncpy(tags_buf,    item.tags.c_str(),    BUF_TAGS    - 1);

    unsigned long len_title   = item.title.length();
    unsigned long len_url     = item.url.length();
    unsigned long len_summary = item.summary.length();
    unsigned long len_content = item.content.length();
    unsigned long len_author  = item.author.length();
    unsigned long len_tags    = item.tags.length();
    unsigned long len_pub     = 0;

    int  is_read_int    = item.is_read ? 1 : 0;
    int  is_starred_int = item.is_starred ? 1 : 0;
    bool null_published = !item.published.has_value();

    if (item.published.has_value()) {
        strncpy(pub_buf, item.published->c_str(), BUF_DATETIME - 1);
        len_pub = item.published->length();
    }

    MYSQL_BIND param[10];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = title_buf;
    param[0].buffer_length = BUF_TITLE;          param[0].length  = &len_title;
    param[1].buffer_type   = MYSQL_TYPE_STRING; param[1].buffer = url_buf;
    param[1].buffer_length = BUF_URL;            param[1].length  = &len_url;
    param[2].buffer_type   = MYSQL_TYPE_STRING; param[2].buffer = summary_buf;
    param[2].buffer_length = BUF_SUMMARY;        param[2].length  = &len_summary;
    param[3].buffer_type   = MYSQL_TYPE_STRING; param[3].buffer = content_buf;
    param[3].buffer_length = BUF_TEXT;           param[3].length  = &len_content;
    param[4].buffer_type   = MYSQL_TYPE_STRING; param[4].buffer = author_buf;
    param[4].buffer_length = BUF_AUTHOR;         param[4].length  = &len_author;
    param[5].buffer_type   = MYSQL_TYPE_STRING; param[5].buffer = pub_buf;
    param[5].buffer_length = BUF_DATETIME;       param[5].length  = &len_pub;
    param[5].is_null       = &null_published;
    param[6].buffer_type   = MYSQL_TYPE_TINY;   param[6].buffer = &is_read_int;
    param[7].buffer_type   = MYSQL_TYPE_TINY;   param[7].buffer = &is_starred_int;
    param[8].buffer_type   = MYSQL_TYPE_STRING; param[8].buffer = tags_buf;
    param[8].buffer_length = BUF_TAGS;           param[8].length  = &len_tags;
    param[9].buffer_type   = MYSQL_TYPE_LONG;   param[9].buffer = &id_local;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// remove / remove_by_source
// ============================================================================
bool ItemRepo::remove(int id) {
    ScopedStmt stmt;
    if (!stmt.prepare("DELETE FROM info_items WHERE id = ?")) return false;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

int ItemRepo::remove_by_source(int source_id) {
    ScopedStmt stmt;
    if (!stmt.prepare("DELETE FROM info_items WHERE source_id = ?")) return 0;

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG; param[0].buffer = &source_id;

    if (!stmt.bind_param(param) || !stmt.execute()) return 0;
    return static_cast<int>(stmt.affected_rows());
}

// ============================================================================
// mark_read / mark_starred / update_tags
// ============================================================================
bool ItemRepo::mark_read(int id, bool is_read) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_items SET is_read = ? WHERE id = ?")) return false;

    int val = is_read ? 1 : 0;
    MYSQL_BIND param[2];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_TINY; param[0].buffer = &val;
    param[1].buffer_type = MYSQL_TYPE_LONG; param[1].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

bool ItemRepo::mark_starred(int id, bool is_starred) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_items SET is_starred = ? WHERE id = ?")) return false;

    int val = is_starred ? 1 : 0;
    MYSQL_BIND param[2];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_TINY; param[0].buffer = &val;
    param[1].buffer_type = MYSQL_TYPE_LONG; param[1].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

bool ItemRepo::update_tags(int id, const std::string& tags) {
    ScopedStmt stmt;
    if (!stmt.prepare("UPDATE info_items SET tags = ? WHERE id = ?")) return false;

    char tag_buf[BUF_TAGS] = {};
    strncpy(tag_buf, tags.c_str(), BUF_TAGS - 1);
    unsigned long tag_len = tags.length();

    MYSQL_BIND param[2];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = tag_buf;
    param[0].buffer_length = BUF_TAGS;           param[0].length  = &tag_len;
    param[1].buffer_type   = MYSQL_TYPE_LONG;   param[1].buffer = &id;

    return stmt.bind_param(param) && stmt.execute() && stmt.affected_rows() > 0;
}

// ============================================================================
// exists_by_url / count
// ============================================================================
bool ItemRepo::exists_by_url(const std::string& url) {
    ScopedStmt stmt;
    if (!stmt.prepare("SELECT COUNT(*) FROM info_items WHERE url = ?")) return false;

    char url_buf[BUF_URL] = {};
    strncpy(url_buf, url.c_str(), BUF_URL - 1);
    unsigned long url_len = url.length();

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type   = MYSQL_TYPE_STRING; param[0].buffer = url_buf;
    param[0].buffer_length = BUF_URL;            param[0].length  = &url_len;

    if (!stmt.bind_param(param) || !stmt.execute()) return false;

    int cnt = 0;
    MYSQL_BIND bind[1];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &cnt;
    if (!stmt.bind_result(bind)) return false;

    return stmt.fetch() == 0 && cnt > 0;
}

int ItemRepo::count(const ItemFilter& filter) {
    std::ostringstream sql;
    sql << "SELECT COUNT(*) FROM info_items WHERE 1=1";

    if (filter.source_id.has_value())  sql << " AND source_id = ?";
    if (filter.is_read.has_value())    sql << " AND is_read = ?";
    if (filter.is_starred.has_value()) sql << " AND is_starred = ?";
    if (!filter.keyword.empty())       sql << " AND title LIKE CONCAT('%',?,'%')";
    if (!filter.tags.empty())          sql << " AND FIND_IN_SET(?, tags) > 0";

    ScopedStmt stmt;
    if (!stmt.prepare(sql.str())) return 0;

    int param_idx = 0;
    int src_id_val = 0, read_val = 0, starred_val = 0;
    char kw_buf[BUF_TITLE] = {}, tag_buf[BUF_TAGS] = {};
    unsigned long kw_len = 0, tag_len = 0;

    MYSQL_BIND param[5];
    memset(param, 0, sizeof(param));

    if (filter.source_id.has_value()) {
        src_id_val = *filter.source_id;
        param[param_idx].buffer_type = MYSQL_TYPE_LONG;
        param[param_idx].buffer      = &src_id_val;
        param_idx++;
    }
    if (filter.is_read.has_value()) {
        read_val = *filter.is_read ? 1 : 0;
        param[param_idx].buffer_type = MYSQL_TYPE_TINY;
        param[param_idx].buffer      = &read_val;
        param_idx++;
    }
    if (filter.is_starred.has_value()) {
        starred_val = *filter.is_starred ? 1 : 0;
        param[param_idx].buffer_type = MYSQL_TYPE_TINY;
        param[param_idx].buffer      = &starred_val;
        param_idx++;
    }
    if (!filter.keyword.empty()) {
        strncpy(kw_buf, filter.keyword.c_str(), BUF_TITLE - 1);
        kw_len = filter.keyword.length();
        param[param_idx].buffer_type   = MYSQL_TYPE_STRING;
        param[param_idx].buffer        = kw_buf;
        param[param_idx].buffer_length = BUF_TITLE;
        param[param_idx].length        = &kw_len;
        param_idx++;
    }
    if (!filter.tags.empty()) {
        strncpy(tag_buf, filter.tags.c_str(), BUF_TAGS - 1);
        tag_len = filter.tags.length();
        param[param_idx].buffer_type   = MYSQL_TYPE_STRING;
        param[param_idx].buffer        = tag_buf;
        param[param_idx].buffer_length = BUF_TAGS;
        param[param_idx].length        = &tag_len;
        param_idx++;
    }

    if (param_idx > 0 && !stmt.bind_param(param)) return 0;
    if (!stmt.execute()) return 0;

    int cnt = 0;
    MYSQL_BIND bind[1];
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &cnt;
    if (!stmt.bind_result(bind)) return 0;

    return (stmt.fetch() == 0) ? cnt : 0;
}

}  // namespace infostream
