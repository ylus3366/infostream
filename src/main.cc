/*
 * main.cc — InfoStream 程序入口
 *
 * 负责：解析命令行参数 → 加载配置 → 初始化数据库 →
 *       创建各层组件 → 启动调度器与 API 服务
 */

#include <cstdlib>
#include <iostream>
#include <string>

#include "infostream/common/types.h"
#include "infostream/common/logger.h"
#include "infostream/storage/database.h"
#include "infostream/storage/source_repo.h"
#include "infostream/storage/item_repo.h"
#include "infostream/storage/tag_repo.h"
#include "infostream/storage/rule_repo.h"
#include "infostream/service/source_service.h"
#include "infostream/service/item_service.h"
#include "infostream/service/tag_service.h"
#include "infostream/service/rule_service.h"

namespace {

struct AppConfig {
    std::string db_host;
    int         db_port     = 3306;
    std::string db_user;
    std::string db_password;
    std::string db_name     = "infostream";
    int         server_port = 8080;
};

/** 从环境变量读取数据库连接信息(避免敏感信息硬编码) */
AppConfig load_config() {
    AppConfig cfg;

    const char* host = std::getenv("MYSQL_HOST");
    if (host) cfg.db_host = host;
    else      cfg.db_host = "127.0.0.1";

    const char* port = std::getenv("MYSQL_PORT");
    if (port) cfg.db_port = std::stoi(port);

    const char* user = std::getenv("MYSQL_USER");
    if (user) cfg.db_user = user;
    else      cfg.db_user = "root";

    const char* pass = std::getenv("MYSQL_PASS");
    if (pass) cfg.db_password = pass;
    else      cfg.db_password = "";

    const char* db = std::getenv("MYSQL_DB");
    if (db) cfg.db_name = db;

    const char* srv_port = std::getenv("INFOSTREAM_PORT");
    if (srv_port) cfg.server_port = std::stoi(srv_port);

    return cfg;
}

}  // anonymous namespace

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    LOG_INFO("InfoStream starting up...");

    // 1. 加载配置
    AppConfig cfg = load_config();
    LOG_INFO("Config loaded: " + cfg.db_host + ":" + std::to_string(cfg.db_port) +
             "/" + cfg.db_name);

    // 2. 初始化数据库连接
    auto& db = infostream::Database::instance();
    if (!db.initialize(cfg.db_host, cfg.db_port, cfg.db_user,
                        cfg.db_password, cfg.db_name)) {
        LOG_ERROR("Failed to initialize database, exiting");
        return 1;
    }

    // 3. 创建各层组件(依赖注入)
    infostream::SourceRepo  source_repo;
    infostream::ItemRepo    item_repo;
    infostream::TagRepo     tag_repo;
    infostream::RuleRepo    rule_repo;

    infostream::SourceService source_svc(source_repo);
    infostream::ItemService   item_svc(item_repo);
    infostream::TagService    tag_svc(tag_repo);
    infostream::RuleService   rule_svc(rule_repo);

    // 4. 启动阶段：打印概览信息
    auto sources = source_svc.get_all_sources();
    if (sources.has_value()) {
        LOG_INFO("Loaded " + std::to_string(sources->size()) + " info sources");
    } else {
        LOG_WARN("Failed to load info sources (database may need init)");
    }

    auto rules = rule_svc.get_enabled_rules();
    if (rules.has_value()) {
        LOG_INFO("Loaded " + std::to_string(rules->size()) + " enabled rules");
    }

    LOG_INFO("InfoStream initialized successfully");
    LOG_INFO("Server port: " + std::to_string(cfg.server_port));
    LOG_INFO("Waiting for scheduler / API server to be wired...");

    // TODO: 启动 API 服务器 (cpp-httplib)
    // TODO: 启动调度器 (Scheduler)
    // 目前程序将在初始化完成后退出
    // 完整版将在此处进入事件循环

    LOG_INFO("InfoStream shutting down");
    db.close();
    return 0;
}
