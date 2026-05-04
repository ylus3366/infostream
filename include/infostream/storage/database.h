/*
 * database.h — MySQL 数据库连接管理器
 *
 * 单例模式, 延迟初始化, 线程安全
 * 提供 RAII 风格预处理语句封装 ScopedStmt
 */

#pragma once

#include <memory>
#include <mutex>
#include <string>

#include <mysql/mysql.h>

namespace infostream {

// ============================================================================
// Database 单例
// ============================================================================

class Database {
public:
    static Database& instance();

    bool initialize(const std::string& host, int port,
                    const std::string& user, const std::string& password,
                    const std::string& dbname);

    MYSQL*  get();
    void    close();
    bool    is_connected();

    bool    begin_transaction();
    bool    commit();
    bool    rollback();

    std::string last_error() const;

private:
    Database()  = default;
    ~Database() = default;

    Database(const Database&)            = delete;
    Database& operator=(const Database&) = delete;

    MYSQL*     m_conn   = nullptr;
    std::mutex m_mutex;
    bool       m_inited = false;
};

// ============================================================================
// ScopedStmt — RAII 预处理语句
// ============================================================================

class ScopedStmt {
public:
    ScopedStmt();
    ~ScopedStmt();

    ScopedStmt(const ScopedStmt&)            = delete;
    ScopedStmt& operator=(const ScopedStmt&) = delete;

    bool prepare(const std::string& sql);
    bool bind_param(MYSQL_BIND* bind_array);
    bool bind_result(MYSQL_BIND* bind_array);
    bool execute();
    int  fetch();

    uint64_t    affected_rows() const;
    uint64_t    last_insert_id() const;
    MYSQL_STMT* raw()      { return m_stmt; }
    std::string error() const;

private:
    MYSQL_STMT* m_stmt = nullptr;
};

}  // namespace infostream
