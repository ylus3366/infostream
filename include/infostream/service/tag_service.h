/*
 * tag_service.h — 标签定义业务服务层
 */

#pragma once

#include <optional>
#include <vector>

#include "infostream/common/types.h"

namespace infostream {

class TagRepo;

class TagService {
public:
    explicit TagService(TagRepo& repo);

    std::optional<std::vector<InfoTag>> get_all_tags();
    std::optional<InfoTag>              get_tag_by_id(int id);
    std::optional<InfoTag>              get_tag_by_name(const std::string& name);

    std::optional<InfoTag> create_tag(const InfoTag& tag);
    bool update_tag(const InfoTag& tag);
    bool delete_tag(int id);

private:
    bool is_valid_color(const std::string& color);
    TagRepo& m_repo;
};

}  // namespace infostream
