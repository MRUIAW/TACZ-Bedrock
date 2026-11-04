#pragma once

#include <cstdint>
#include <filesystem>
#include <string_view>
#include "model/TrailBreadcrumb.h"

namespace tacz::client::trailbreadcrumb {
bool initialize(std::filesystem::path const& dataDir) noexcept;
unsigned route() noexcept;
unsigned submit() noexcept;
unsigned captureAttempt() noexcept;
void bind(unsigned sample,uint32_t token) noexcept;
void effectName(std::string_view name) noexcept;
bool armExperiment() noexcept;
void experiment(uint32_t token,char const* phase,std::string_view effect,bool captured=false,bool appended=false) noexcept;
unsigned claim(uint32_t token,model::trailbreadcrumb::Phase phase) noexcept;
// sample=0 is a no-op. No game API or asynchronous logger inside the writer.
void write(unsigned sample,char const* stage,uint32_t token=0,std::string_view detail={}) noexcept;
// Single completion record per preparation epoch, independent of submit window.
void prepared(uint64_t epoch,int64_t resourcesMs,int64_t mapMs,int64_t totalMs) noexcept;
} // namespace tacz::client::trailbreadcrumb
