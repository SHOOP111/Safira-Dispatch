#pragma once

#include "safira/session.hpp"

#include <filesystem>

namespace safira {

// Publish a complete snapshot beside the previous one, then replace it.
// The caller chooses the slot path. Missing parent directories are created.
bool saveRun(const std::filesystem::path& file, const Run& run);

// Missing, unsupported and invalid snapshots return no run. The active
// session is unaffected until the caller passes a result to Session::resume.
std::optional<Run> loadRun(const std::filesystem::path& file);

} // namespace safira
