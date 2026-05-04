/*
 * database.cc — MySQL 数据库连接管理器实现
 */

#include "infostream/storage/database.h"
#include "infostream/common/logger.h"

#include <cstring>

namespace infostream {

// ============================================================================
// Database 单例
// ============================================================================

Database& Database::instance() {
    static Database db;
    return db;
}

bool Database::initialize(const std::string& host, int port,
                           const std::string& user, const std::string& password,
                           const std::string& dbname) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_inited && m_conn) {
        LOG_WARN("Database already initialized, ignoring duplicate call");
        return true;
    }

    m_conn = mysql_init(nullptr);
    if (!m_conn) {
        LOG_ERROR("mysql_init() failed: out of memory");
        return false;
    }

    // 强制 utf8mb4 字符集
    mysql_options(m_conn, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    // 自动重连
    bool reconnect = 1;
    mysql_options(m_conn, MYSQL_OPT_RECONNECT, &reconnect);

    if (!mysql_real_connect(m_conn, host.c_str(), user.c_str(),
                             password.c_str(), dbname.c_str(), port,
                             nullptr, 0)) {
        LOG_ERROR(std::string("MySQL connect failed [") + host + ":" +
                  std::to_string(port) + "/" + dbname + "]: " +
                  mysql_error(m_conn));
        mysql_close(m_conn);
        m_conn = nullptr;
        return false;
    }

    m_inited = true;
    LOG_INFO("MySQL connected: " + host + ":" + std::to_string(port) +
             "/" + dbname);
    return true;
}

MYSQL* Database::get() { return m_conn; }

void Database::close() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_conn) {
        mysql_close(m_conn);
        m_conn   = nullptr;
        m_inited = false;
        LOG_INFO("MySQL connection closed");
    }
}

bool Database::is_connected() {
    if (!m_conn) return false;
    return mysql_ping(m_conn) == 0;
}

bool Database::begin_transaction() {
    if (!m_conn) return false;
    return mysql_query(m_conn, "START TRANSACTION") == 0;
}

bool Database::commit() {
    if (!m_conn) return false;
    return mysql_query(m_conn, "COMMIT") == 0;
}

bool Database::rollback() {
    if (!m_conn) return false;
    return mysql_query(m_conn, "ROLLBACK") == 0;
}

std::string Database::last_error() const {
    if (!m_conn) return "no connection";
    return std::string(mysql_error(m_conn));
}

// ============================================================================
// ScopedStmt — RAII 预处理语句
// ============================================================================

ScopedStmt::ScopedStmt() {
    MYSQL* conn = Database::instance().get();
    if (conn) m_stmt = mysql_stmt_init(conn);
    if (!m_stmt) LOG_ERROR("mysql_stmt_init() failed");
}

ScopedStmt::~ScopedStmt() {
    if (m_stmt) {
        mysql_stmt_close(m_stmt);
        m_stmt = nullptr;
    }
}

bool ScopedStmt::prepare(const std::string& sql) {
    if (!m_stmt) return false;
    int rc = mysql_stmt_prepare(m_stmt, sql.c_str(), sql.length());
    if (rc != 0) {
        LOG_ERROR(std::string("mysql_stmt_prepare failed: ") +
                  mysql_stmt_error(m_stmt) + " SQL: " + sql);
        return false;
    }
    return true;
}

bool ScopedStmt::bind_param(MYSQL_BIND* bind_array) {
    if (!m_stmt) return false;
    return mysql_stmt_bind_param(m_stmt, bind_array) == 0;
}

bool ScopedStmt::bind_result(MYSQL_BIND* bind_array) {
    if (!m_stmt) return false;
    return mysql_stmt_bind_result(m_stmt, bind_array) == 0;
}

bool ScopedStmt::execute() {
    if (!m_stmt) return false;
    int rc = mysql_stmt_execute(m_stmt);
    if (rc != 0) {
        LOG_ERROR(std::string("mysql_stmt_execute failed: ") +
                  mysql_stmt_error(m_stmt));
        return false;
    }
    return true;
}

int ScopedStmt::fetch() {
    if (!m_stmt) return 1;
    return mysql_stmt_fetch(m_stmt);
}

uint64_t ScopedStmt::affected_rows() const {
    if (!m_stmt) return 0;
    return mysql_stmt_affected_rows(m_stmt);
}

uint64_t ScopedStmt::last_insert_id() const {
    if (!m_stmt) return 0;
    return mysql_stmt_insert_id(m_stmt);
}

std::string ScopedStmt::error() const {
    if (!m_stmt) return "no statement";
    return std::string(mysql_stmt_error(m_stmt));
}

}  // namespace infostream
