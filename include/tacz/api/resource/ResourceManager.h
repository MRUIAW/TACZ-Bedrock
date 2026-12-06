#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "tacz/api/Macro.h"

namespace tacz::api::resource {

/// 外部枪包注册：供附属模组注册额外的枪包目录，与 TaCZ 默认的 `gunpacks/` 目录一起在启动和 `/tacz reload` 时扫描加载。
/// 线程安全，可在任意线程调用；在 TaCZ 的 `load()` 之前注册的目录会参与首次加载，之后注册的需调用 `reload()` 才生效。
/// 与 Java 不同：Java 会把注册的文件夹解压/导出到枪包安装目录再加载，这里直接从注册的路径原地加载，不复制文件。
/// 对应 Java：com.tacz.guns.api.resource.ResourceManager
class ResourceManager {
public:
    /// 一个已注册的额外枪包条目。
    /// 对应 Java：com.tacz.guns.api.resource.ResourceManager.ExtraEntry
    struct ExtraEntry {
        /// 注册方模组名（Java 中为模组主类 `modMainClass`）。
        std::string           modName;
        /// 注册的目录路径。
        std::filesystem::path srcPath;
        /// `srcPath` 的最后一级目录名。
        std::string           extraDirName;
    };

    /// 注册一个额外枪包文件夹（或包含多个枪包的父文件夹）参与加载。
    /// 路径为空时忽略；同一路径重复注册只保留第一次。加载时路径不存在会被跳过。
    TACZ_API static void registerExportResource(std::string const& modName, std::filesystem::path const& extraFolderPath);

    /// 旧名字的别名，行为与 `registerExportResource` 完全相同。
    /// 与 Java 不同：Java 中该方法已弃用、只打印警告不做任何事；这里仍会注册。
    TACZ_API static void registerExtraGunPack(std::string const& modName, std::filesystem::path const& extraFolderPath);

    /// 返回全部已注册额外枪包条目的快照（按注册顺序）。对应 Java 的 `EXTRA_ENTRIES`。
    TACZ_NDAPI static std::vector<ExtraEntry> getExtraEntries();

    /// 立即在调用线程重新加载全部枪包（默认目录加全部已注册条目），完成后原子替换枪包注册表，
    /// 效果同 `/tacz reload` 的枪包重载部分。基岩版特有（Java 无此方法）。
    TACZ_API static void reload();
};

} // namespace tacz::api::resource
