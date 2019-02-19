#include "logger/project_context_factory.h"

#include "./logging.h"

#include "config/metric_definition.pb.h"
#include "config/project.pb.h"
#include "config/project_configs.h"

namespace cobalt {
namespace logger {

ProjectContextFactory::ProjectContextFactory(
    std::string cobalt_registry_bytes) {}

std::unique_ptr<ProjectContext> ProjectContextFactory::TakeUniqueProjectContext(
    ReleaseStage release_stage) {
  if (!is_single_project()) {
    return nullptr;
  }
  is_valid_ = false;
  return std::make_unique<ProjectContext>(
      project_configs_->single_customer_id(),
      project_configs_->single_customer_name(),
      project_configs_->TakeSingleProjectConfig(), release_stage);
}

std::unique_ptr<encoder::ProjectContext>
ProjectContextFactory::TaketUniqueLegacyProjectContext() {
  return nullptr;
}

std::unique_ptr<ProjectContext> ProjectContextFactory::NewProjectContext(
    std::string customer_name, std::string project_name, ReleaseStage) {
  if (!is_valid() || project_configs_ == nullptr) {
    return nullptr;
  }
  const auto* customer_config =
      project_configs_->GetCustomerConfig(customer_name);
  if (!customer_config) {
    return nullptr;
  }
  const auto* project_config =
      project_configs_->GetProjectConfig(customer_name, project_name);
  if (!project_config) {
    return nullptr;
  }
  return std::make_unique<ProjectContext>(customer_config->customer_id(),
                                          customer_name, project_config,
                                          release_stage);
}
std::unique_ptr<encoder::ProjectContext>
ProjectContextFactory::NewLegacyProjectContext(uint32_t customer_id,
                                               uint32_t project_id) {
  return nullptr;
}

}  // namespace logger
}  // namespace cobalt
