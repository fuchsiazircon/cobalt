#include "logger/project_context_factory.h"

#include "./logging.h"

#include "config/metric_definition.pb.h"
#include "config/project.pb.h"
#include "config/project_configs.h"

namespace cobalt {
namespace logger {

ProjectContextFactory::ProjectContextFactory(
    std::string cobalt_registry_base64) {}

std::unique_ptr<ProjectContext> ProjectContextFactory::TakeUniqueProjectContext(
    ReleaseStage release_stage) {
  if (!is_valid() || !is_single_project()) {
    return nullptr;
  }
  CHECK(project_configs_);
  return std::make_unique<ProjectContext>(
      project_configs_->single_customer_id(),
      project_configs_->single_project_id(),
      project_configs_->single_customer_name(),
      project_configs_->single_project_name(), std::move(metric_definitions),
      release_stage);
}

std::unique_ptr<encoder::ProjectContext> TaketUniqueLegacyProjectContext() {
  return nullptr;
}

std::unique_ptr<ProjectContext> NewProjectContext(
    std::string customer_name, std::string project_name,
    ReleaseStage release_stage = GA) {
  return nullptr;
}
std::unique_ptr<encoder::ProjectContext> NewLegacyProjectContext(
    uint32_t customer_id, uint32_t project_id) {
  return nullptr;
}

}  // namespace logger
}  // namespace cobalt
