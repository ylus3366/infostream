# InfoStream — 开发文档

## 1. 项目概述

InfoStream 是一款自托管的个人信息流收集平台，基于 C++ 后端与 Web 前端实现多源信息聚合、过滤与阅读管理。

### 1.1 项目定位

- 轻量级、可自部署的个人信息聚合工具
- 单机运行，无需外部服务依赖
- 面向开发者用户，配置驱动，易于扩展

### 1.2 技术栈

| 层级 | 技术 | 用途 |
|------|------|------|
| 核心引擎 | C++17 | 抓取、解析、过滤、存储 |
| 存储层 | MySQL 8.0+ | 结构化数据持久化 |
| HTTP 客户端 | libcurl | 远程信息源抓取 |
| HTTP 服务端 | cpp-httplib | 提供前端 API 及静态文件 |
| HTML 解析 | Gumbo-parser / 自实现 | 网页内容提取 |
| RSS/Atom 解析 | 自实现（XML 拉取解析） | 订阅源解析 |
| 构建系统 | CMake (≥3.16) | 项目构建与依赖管理 |
| 前端 | HTML + CSS + JavaScript | 用户阅读界面 |

---

## 2. 系统架构

### 2.1 分层设计

```
┌─────────────────────────────────────────────────┐
│                  前端层 (Web UI)                  │
│          HTML + CSS + JavaScript                │
│          阅读面板 / 搜索 / 订阅管理              │
└──────────────────────┬──────────────────────────┘
                       │ HTTP REST API
┌──────────────────────▼──────────────────────────┐
│                  接口层 (API)                     │
│              cpp-httplib HTTP Server             │
│         /api/sources  /api/items  /api/tags      │
└──────────────────────┬──────────────────────────┘
                       │
┌──────────────────────▼──────────────────────────┐
│                  业务逻辑层                       │
│  ┌──────────┐  ┌────────┐  ┌────────┐          │
│  │ 调度器    │  │ 解析器  │  │ 过滤器  │          │
│  │ (定时抓取)│  │(HTML/  │  │(关键词/ │          │
│  │           │  │ RSS)   │  │ 规则)   │          │
│  └──────────┘  └────────┘  └────────┘          │
└──────────────────────┬──────────────────────────┘
                       │
┌──────────────────────▼──────────────────────────┐
│                  存储层 (Storage)                 │
│                   MySQL                          │
│      info_sources / info_items / info_tags / info_rules 表          │
└─────────────────────────────────────────────────┘
```

### 2.2 模块划分

| 模块 | 职责 | 核心文件 |
|------|------|----------|
| `core` | 引擎入口、配置加载、模块编排 | `Engine`, `Config` |
| `fetcher` | 基于 libcurl 的 HTTP 请求封装 | `HttpClient` |
| `scheduler` | 定时任务调度、抓取队列管理 | `Scheduler`, `Task` |
| `parser` | RSS/Atom/HTML 内容解析与正文提取 | `RssParser`, `HtmlParser` |
| `filter` | 关键词匹配、规则过滤、去重 | `FilterEngine`, `Dedup` |
| `storage` | MySQL 数据库操作封装 | `Database`, `Repository` |
| `server` | HTTP API 服务与静态资源托管 | `ApiServer` |
| `frontend` | Web 静态页面 | `index.html`, `app.js`, `style.css` |

---

## 3. 数据库设计

建库建表脚本位于项目根目录 `schema.sql`，可直接在 MySQL 中执行。

```bash
mysql -u root -p < schema.sql
```

### 3.1 完整建表脚本 (`schema.sql`)

```sql
-- InfoStream Database Schema (MySQL)
-- 使用方法: mysql -u root -p < schema.sql

-- 建库
CREATE DATABASE IF NOT EXISTS infostream
    DEFAULT CHARSET utf8mb4
    DEFAULT COLLATE utf8mb4_unicode_ci;

USE infostream;

-- 信息源配置表
CREATE TABLE IF NOT EXISTS info_sources (
    id              INT             NOT NULL AUTO_INCREMENT PRIMARY KEY,
    name            VARCHAR(255)    NOT NULL,
    url             VARCHAR(2048)   NOT NULL,
    source_type     VARCHAR(10)     NOT NULL COMMENT 'rss | atom | web | api',
    fetch_interval  INT             NOT NULL DEFAULT 3600,
    enabled         TINYINT(1)      NOT NULL DEFAULT 1,
    tags            VARCHAR(500)    NOT NULL DEFAULT '',
    created_at      DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at      DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    CHECK (source_type IN ('rss', 'atom', 'web', 'api'))
) ENGINE=InnoDB;

-- 抓取条目表
CREATE TABLE IF NOT EXISTS info_items (
    id          INT             NOT NULL AUTO_INCREMENT PRIMARY KEY,
    source_id   INT             NOT NULL,
    title       VARCHAR(500)    NOT NULL,
    url         VARCHAR(2048)   NOT NULL,
    summary     VARCHAR(1000)   NOT NULL DEFAULT '',
    content     TEXT,
    author      VARCHAR(200)    NOT NULL DEFAULT '',
    published   DATETIME        NULL,
    fetched_at  DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    is_read     TINYINT(1)      NOT NULL DEFAULT 0,
    is_starred  TINYINT(1)      NOT NULL DEFAULT 0,
    tags        VARCHAR(500)    NOT NULL DEFAULT '',
    UNIQUE KEY uk_url (url(191)),
    CONSTRAINT fk_items_source FOREIGN KEY (source_id) REFERENCES info_sources(id) ON DELETE CASCADE
) ENGINE=InnoDB;

-- 标签定义表
CREATE TABLE IF NOT EXISTS info_tags (
    id      INT             NOT NULL AUTO_INCREMENT PRIMARY KEY,
    name    VARCHAR(100)    NOT NULL,
    color   VARCHAR(7)      NOT NULL DEFAULT '#4A90D9',
    UNIQUE KEY uk_tag_name (name)
) ENGINE=InnoDB;

-- 过滤规则表
CREATE TABLE IF NOT EXISTS info_rules (
    id           INT            NOT NULL AUTO_INCREMENT PRIMARY KEY,
    match_field  VARCHAR(20)   NOT NULL COMMENT 'title | content | author | tags',
    keyword      VARCHAR(255)  NOT NULL,
    rule_action  VARCHAR(10)   NOT NULL COMMENT 'tag | skip | star',
    target       VARCHAR(255)  NOT NULL DEFAULT '',
    enabled      TINYINT(1)    NOT NULL DEFAULT 1,
    CHECK (match_field IN ('title', 'content', 'author', 'tags')),
    CHECK (rule_action IN ('tag', 'skip', 'star'))
) ENGINE=InnoDB;

-- 索引
CREATE INDEX idx_info_items_source        ON info_items(source_id);
CREATE INDEX idx_info_items_published     ON info_items(published);
CREATE INDEX idx_info_items_is_read       ON info_items(is_read);
CREATE INDEX idx_info_items_url           ON info_items(url(191));
CREATE INDEX idx_info_rules_match_field   ON info_rules(match_field);
```

---

## 4. 模块详细设计

### 4.1 配置模块 (`core/config.h`)

系统配置分为两层：

**① 应用配置 (`config.json`)** — 程序启动时读取的全局参数，不包含信息源定义。

```json
{
    "server": {
        "host": "127.0.0.1",
        "port": 8080,
        "web_root": "../frontend"
    },
    "database": {
        "host": "${MYSQL_HOST}",
        "port": "${MYSQL_PORT}",
        "user": "${MYSQL_USER}",
        "password": "${MYSQL_PASS}",
        "dbname": "${MYSQL_DB}"
    },
    "fetcher": {
        "user_agent": "InfoStream/1.0",
        "timeout_ms": 15000,
        "max_redirects": 5
    },
    "scheduler": {
        "default_interval": 3600,
        "max_concurrent": 3
    }
}
```

> 实际运行时，程序通过 `getenv("MYSQL_HOST")` 等调用从环境变量读取数据库连接信息，避免敏感信息硬编码。
```

**② 信息源配置 (`info_sources` 表)** — 通过 API 或直接 SQL 插入，不写在 `config.json` 中。程序启动后从数据库加载所有已启用的源，注册到调度器。

信息源配置有两种途径：

- **方式一（启动后通过 API 添加）：**

```bash
curl -X POST http://127.0.0.1:8080/api/sources \
  -H "Content-Type: application/json" \
  -d '{
    "name": "36氪",
    "url": "https://36kr.com/feed",
    "source_type": "rss",
    "fetch_interval": 1800,
    "tags": "科技,创业"
  }'
```

- **方式二（首次运行前直接 SQL 插入）：**

```bash
mysql -u root -p infostream -e "
INSERT INTO info_sources (name, url, source_type, fetch_interval, tags)
VALUES ('Hacker News', 'https://news.ycombinator.com/rss', 'rss', 3600, '技术,英文');
INSERT INTO info_sources (name, url, source_type, fetch_interval, tags)
VALUES ('知乎日报', 'https://daily.zhihu.com/story/rss', 'rss', 1800, '综合');
"
```

### 4.2 抓取模块 (`fetcher/`)

**HttpClient** 封装 libcurl 的简易接口：

- `HttpGet(url, headers) → Response{status, body, error}`
- 支持超时控制、重定向跟踪、自定义 User-Agent
- 非阻塞调用（由调度器在独立线程中执行）

### 4.3 调度器 (`scheduler/`)

**Scheduler** 管理所有信息源的抓取周期：

- 启动时为每个启用的 `source` 注册定时任务
- 使用最小堆或轮询方式管理任务队列
- 到点时创建抓取任务，提交至线程池执行
- 支持手动触发单条源立即抓取
- 抓取完成后自动调用解析→过滤→存储流水线

执行流水线：

```
source到期 ──→ HttpClient.Get(url)
                  │
                  ▼
           判断类型: RSS / Atom / HTML / API
                  │
                  ▼
           Parser.Parse(raw)
                  │
                  ▼
           FilterEngine.Apply(items)
                  │
                  ▼
           Database.Save(items)
```

### 4.4 解析模块 (`parser/`)

**RssParser** / **HtmlParser**：

- RSS/Atom 解析：XML 拉取解析，提取 title, link, description, pubDate, author
- HTML 解析：基于 Gumbo-parser 遍历 DOM 树，提取正文（类 Readability 算法）
- 统一输出结构：

```cpp
struct FeedItem {
    std::string title;
    std::string url;
    std::string summary;
    std::string content;    // 全文(HTML 解析后)
    std::string author;
    std::time_t published;
};
```

### 4.5 过滤模块 (`filter/`)

**FilterEngine** 对解析后的条目执行链式规则：

1. **去重** — 按 URL 或标题相似度（编辑距离）判断是否已存在
2. **关键词匹配** — 遍历 `info_rules` 表，对 `match_field` 字段执行子串/正则匹配
3. **动作执行** — 匹配后执行打标签、跳过入库、标星等操作

### 4.6 存储模块 (`storage/`)

**Database** 封装 MySQL 操作：

- 连接管理：单例模式，延迟初始化
- Repository 模式：`SourceRepo`, `ItemRepo`, `TagRepo`, `RuleRepo`
- 基础 CRUD + 分页查询 + 条件过滤接口

```cpp
// ItemRepo 示例接口
class ItemRepo {
    std::vector<Item> list(int page, int page_size, const Filter& f);
    Item get_by_id(int id);
    bool mark_read(int id);
    bool mark_starred(int id, bool starred);
    bool add_tag(int id, const std::string& tag);
    bool exists_by_url(const std::string& url);
    int  count(const Filter& f);
};
```

### 4.7 API 服务模块 (`server/`)

基于 cpp-httplib 的 REST API，返回 JSON 格式数据。

| 方法 | 路径 | 说明 |
|------|------|------|
| GET | `/api/sources` | 获取所有信息源 |
| POST | `/api/sources` | 添加信息源 |
| PUT | `/api/sources/:id` | 更新信息源配置 |
| DELETE | `/api/sources/:id` | 删除信息源 |
| POST | `/api/sources/:id/fetch` | 手动触发抓取 |
| GET | `/api/items` | 获取条目列表（支持分页/过滤） |
| GET | `/api/items/:id` | 获取条目详情 |
| PUT | `/api/items/:id/read` | 标记已读 |
| PUT | `/api/items/:id/star` | 标星/取消标星 |
| GET | `/api/tags` | 获取标签列表 |
| GET | `/api/rules` | 获取过滤规则列表 |
| POST | `/api/rules` | 添加过滤规则 |
| DELETE | `/api/rules/:id` | 删除过滤规则 |
| GET | `/api/stats` | 获取统计概览数据 |
| GET | `/` | 静态文件（前端入口） |

---

## 5. 项目目录结构

```
infostream/
├── CMakeLists.txt              # 顶层构建文件
├── config.json                 # 默认配置文件
├── data/                       # 运行时数据目录(DB等)
├── third_party/                # 第三方依赖(作为git submodule或fetch)
├── src/
│   ├── main.cpp                # 程序入口
│   ├── core/
│   │   ├── config.h
│   │   ├── config.cpp
│   │   ├── engine.h            # 引擎编排主类
│   │   └── engine.cpp
│   ├── fetcher/
│   │   ├── http_client.h
│   │   └── http_client.cpp
│   ├── scheduler/
│   │   ├── scheduler.h
│   │   ├── scheduler.cpp
│   │   └── task.h
│   ├── parser/
│   │   ├── rss_parser.h
│   │   ├── rss_parser.cpp
│   │   ├── html_parser.h
│   │   └── html_parser.cpp
│   ├── filter/
│   │   ├── filter_engine.h
│   │   ├── filter_engine.cpp
│   │   └── dedup.h
│   ├── storage/
│   │   ├── database.h
│   │   ├── database.cpp
│   │   ├── source_repo.h
│   │   ├── source_repo.cpp
│   │   ├── item_repo.h
│   │   ├── item_repo.cpp
│   │   ├── tag_repo.h
│   │   ├── tag_repo.cpp
│   │   ├── rule_repo.h
│   │   └── rule_repo.cpp
│   ├── server/
│   │   ├── api_server.h
│   │   ├── api_server.cpp
│   │   ├── api_routes.cpp      # 路由注册与请求处理
│   │   └── json_helper.h       # JSON 序列化辅助
│   └── common/
│       ├── types.h             # 公共数据结构定义
│       ├── logger.h            # 简易日志
│       └── logger.cpp
├── frontend/
│   ├── index.html
│   ├── css/
│   │   └── style.css
│   └── js/
│       ├── app.js              # 主应用逻辑
│       ├── api.js              # API 请求封装
│       └── views/              # 各视图模块
│           ├── source_list.js
│           ├── item_list.js
│           └── item_detail.js
└── tests/
    ├── CMakeLists.txt
    ├── test_parser.cpp
    ├── test_filter.cpp
    ├── test_storage.cpp
    └── data/                   # 测试用样本文件
```

---

## 6. 构建系统

### 6.1 依赖管理

| 依赖 | 版本 | 获取方式 |
|------|------|----------|
| MySQL | ≥8.0 | `libmysqlclient-dev` / `mysql-connector-cpp` |
| libcurl | ≥7.68 | `libcurl4-openssl-dev` |
| cpp-httplib | ≥0.14 | FetchContent / 手动拷贝 |
| Gumbo-parser | ≥0.12 | `libgumbo-dev` 或源码 |
| nlohmann/json | ≥3.11 | FetchContent / 单头文件 |

### 6.2 CMake 配置概要

```cmake
cmake_minimum_required(VERSION 3.16)
project(InfoStream VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(CURL REQUIRED)
find_package(Gumbo REQUIRED)

# MySQL Connector/C++
find_package(MySQL REQUIRED)

# cpp-httplib: header-only
include(FetchContent)
FetchContent_Declare(httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.14.3)
FetchContent_MakeAvailable(httplib)

# nlohmann/json: header-only
FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3)
FetchContent_MakeAvailable(json)

add_executable(infostream src/main.cpp ...)
target_link_libraries(infostream
    PRIVATE
        MySQL::client
        CURL::libcurl
        Gumbo::gumbo
        httplib::httplib
        nlohmann_json::nlohmann_json)
```

---

## 7. 数据流

### 7.1 定时抓取流程

```
时间轴    调度器                抓取线程池               解析器         过滤器         数据库
 │         │                      │                      │              │              │
 │   source到期                   │                      │              │              │
 │─────── 提交抓取任务 ──────────► │                      │              │              │
 │         │                   GET url                    │              │              │
 │         │───────────────────► libcurl                  │              │              │
 │         │◄────────────────── response                  │              │              │
 │         │                      │                      │              │              │
 │         │          判断类型并提交解析                   │              │              │
 │         │─────────────────────────────────────────────►│              │              │
 │         │                      │                      │ 解析raw      │              │
 │         │                      │                      │──────►       │              │
 │         │                      │                      │ FeedItem[]   │              │
 │         │                      │                      │─────────────►│              │
 │         │                      │                      │              │ 去重+过滤     │
 │         │                      │                      │              │──────►       │
 │         │                      │                      │              │  checking     │
 │         │                      │                      │              │◄──────       │
 │         │                      │                      │  有效条目     │              │
 │         │                      │                      │◄─────────────│              │
 │         │                      │                      │              │              │
 │         │                      │   批量写入            │              │              │
 │         │                      │◄───────────────────────────────────────────────────►│
 │         │                      │                      │              │              │
 │         │                      │   完成回调            │              │              │
 │         │◄─────────────────────│                      │              │              │
```

### 7.2 用户阅读流程

```
浏览器                            API 服务                        数据库
  │                                  │                              │
  │  GET /                           │                              │
  │─────────────────────────────────►│                              │
  │◄────────── index.html ──────────│                              │
  │                                  │                              │
  │  GET /api/items?page=1&unread=1  │                              │
  │─────────────────────────────────►│                              │
  │                                  │  SELECT items ...            │
  │                                  │──────────────────────────────►│
  │                                  │◄───────── rows ─────────────│
  │◄───────── JSON[{...}] ─────────│                              │
  │                                  │                              │
  │  PUT /api/items/42/read          │                              │
  │─────────────────────────────────►│                              │
  │                                  │  UPDATE is_read=1            │
  │                                  │──────────────────────────────►│
  │◄───────── {"ok":true} ─────────│                              │
```

---

## 8. 开发路线图

### 阶段一：基础框架（第 1-2 周）

- [x] 项目初始化、CMake 构建系统配置
- [x] 配置模块实现
- [x] 日志模块实现
- [x] 公共数据结构定义
- [ ] 数据库模块：MySQL 初始化与建表

### 阶段二：抓取与解析（第 3-4 周）

- [ ] HttpClient 封装（libcurl）
- [ ] RSS/Atom 解析器
- [ ] HTML 解析器与正文提取
- [ ] 调度器与任务队列

### 阶段三：过滤与存储（第 5 周）

- [ ] 去重引擎
- [ ] 关键词过滤与规则引擎
- [ ] 完整存储层 Repository 实现

### 阶段四：API 与前端（第 6-7 周）

- [ ] API 服务端搭建（cpp-httplib）
- [ ] REST API 路由实现
- [ ] 前端页面：订阅源管理
- [ ] 前端页面：条目列表与阅读
- [ ] 前端页面：搜索与过滤

### 阶段五：集成与打磨（第 8 周）

- [ ] 端到端流程联调
- [ ] 错误处理与异常边界完善
- [ ] 配置文档与使用说明

---

## 9. 编码规范

- **语言标准**：C++17
- **命名风格**：类 `PascalCase`，函数/变量 `snake_case`，成员变量 `m_` 前缀
- **头文件**：使用 `#pragma once`
- **代码风格**：遵循 Google C++ Style Guide 子集，使用 clang-format 统一
- **错误处理**：返回 `std::optional<T>` 或 `expected<T, Error>` 风格，不抛异常（允许构造/边界异常）
- **日志分级**：`INFO / WARN / ERROR`

---

## 10. 运行方式

```bash
# 构建
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)

# 运行
./infostream ../config.json

# 访问
# http://127.0.0.1:8080
```
