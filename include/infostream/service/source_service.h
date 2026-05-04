/*
 * source_service.h — 信息源业务服务层
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class SourceRepo;

class SourceService {
public:
    explicit SourceService(SourceRepo& repo);

    std::optional<std::vector<InfoSource>> get_all_sources();
    std::optional<std::vector<InfoSource>> get_enabled_sources();
    std::optional<InfoSource>              get_source_by_id(int id);
    std::optional<std::vector<InfoSource>> search_sources(const std::string& keyword);

    std::optional<InfoSource> add_source(const InfoSource& source);
    bool update_source(const InfoSource& source);
    bool delete_source(int id);
    bool toggle_source(int id, bool enabled);

    int  get_source_count();

private:
    std::string validate(const InfoSource& source);
    SourceRepo& m_repo;
};

}  // namespace infostream
