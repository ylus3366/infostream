-- InfoStream Database Schema (MySQL)
-- 使用方法: mysql -u root -p < schema.sql

-- 建库
CREATE DATABASE IF NOT EXISTS infostream
    DEFAULT CHARSET utf8mb4
    DEFAULT COLLATE utf8mb4_unicode_ci;

USE infostream;

-- 信息源配置表
CREATE TABLE IF NOT EXISTS infostream.info_sources (
    id              INT             NOT NULL AUTO_INCREMENT PRIMARY KEY,
    name            VARCHAR(255)    NOT NULL,
    url             VARCHAR(2048)   NOT NULL,
    source_type     ENUM('rss','atom','web','api') NOT NULL COMMENT 'rss | atom | web | api',
    fetch_interval  INT             NOT NULL DEFAULT 3600 COMMENT '抓取间隔(秒)',
    enabled         TINYINT(1)      NOT NULL DEFAULT 1,
    tags            VARCHAR(500)    NOT NULL DEFAULT '' COMMENT '逗号分隔标签',
    created_at      DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at      DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 抓取条目表
CREATE TABLE IF NOT EXISTS infostream.info_items (
    id          INT             NOT NULL AUTO_INCREMENT PRIMARY KEY,
    source_id   INT             NOT NULL,
    title       VARCHAR(500)    NOT NULL,
    url         VARCHAR(2048)   NOT NULL,
    summary     VARCHAR(1000)   NOT NULL DEFAULT '',
    content     TEXT,
    author      VARCHAR(200)    NOT NULL DEFAULT '',
    published   DATETIME        NULL COMMENT '原文发布时间',
    fetched_at  DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    is_read     TINYINT(1)      NOT NULL DEFAULT 0,
    is_starred  TINYINT(1)      NOT NULL DEFAULT 0,
    tags        VARCHAR(500)    NOT NULL DEFAULT '',
    UNIQUE KEY uk_url (url(191)),
    KEY idx_items_source (source_id),
    CONSTRAINT fk_items_source FOREIGN KEY (source_id) REFERENCES info_sources(id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 标签定义表
CREATE TABLE IF NOT EXISTS infostream.info_tags (
    id      INT             NOT NULL AUTO_INCREMENT PRIMARY KEY,
    name    VARCHAR(100)    NOT NULL,
    color   VARCHAR(7)      NOT NULL DEFAULT '#4A90D9',
    UNIQUE KEY uk_tag_name (name)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 过滤规则表
CREATE TABLE IF NOT EXISTS infostream.info_rules (
    id           INT            NOT NULL AUTO_INCREMENT PRIMARY KEY,
    match_field  ENUM('title','content','author','tags') NOT NULL COMMENT '匹配字段',
    keyword      VARCHAR(255)   NOT NULL,
    rule_action  ENUM('tag','skip','star') NOT NULL COMMENT '执行动作',
    target       VARCHAR(255)   NOT NULL DEFAULT '' COMMENT '动作参数(标签名)',
    enabled      TINYINT(1)     NOT NULL DEFAULT 1
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 索引
CREATE INDEX idx_info_items_source    ON info_items(source_id);
CREATE INDEX idx_info_items_published ON info_items(published);
CREATE INDEX idx_info_items_is_read   ON info_items(is_read);
CREATE INDEX idx_info_items_url       ON info_items(url(191));
CREATE INDEX idx_info_rules_match_field ON info_rules(match_field);
