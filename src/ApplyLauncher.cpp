#include "ApplyLauncher.h"

#include "ErrorUtil.h"
#include "ProcessWait.h"
#include "util/PathUtil.h"
#include "util/Sha256.h"

#include <filesystem>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace autoupdater {

namespace {

std::uint64_t currentProcessId() {
#ifdef _WIN32
    return static_cast<std::uint64_t>(GetCurrentProcessId());
#else
    return static_cast<std::uint64_t>(getpid());
#endif
}

// Launch from a staged copy so the installed updater executable can itself be
// replaced by the update that is about to run. On Windows the running image is
// locked and cannot be overwritten in place.
Result<std::filesystem::path> prepareLauncherCopy(const Config& config, ErrorPhase phase) {
    const auto fail = [phase](ErrorCode code, std::string message) {
        return Result<std::filesystem::path>::fail(
            detail::withErrorPhase({code, std::move(message), ErrorPhase::General}, phase));
    };

    const auto& source = config.updaterExecutable;
    std::error_code ec;
    const bool sourceExists = std::filesystem::exists(source, ec);
    if (ec) {
        return fail(ErrorCode::FileSystemError, "Failed to inspect updaterExecutable: " + ec.message());
    }
    if (!sourceExists) {
        return fail(ErrorCode::ApplyLaunchFailed, "updaterExecutable does not exist");
    }
    const auto sourceStatus = std::filesystem::status(source, ec);
    if (ec) {
        return fail(ErrorCode::FileSystemError, "Failed to inspect updaterExecutable: " + ec.message());
    }
    if (!std::filesystem::is_regular_file(sourceStatus)) {
        return fail(ErrorCode::ApplyLaunchFailed, "updaterExecutable is not a regular file");
    }

    const auto fileName = source.filename();
    if (fileName.empty()) {
        return fail(ErrorCode::ApplyLaunchFailed, "updaterExecutable has no file name");
    }

    const auto launcherDir = config.tempDir / "launcher";
    std::filesystem::create_directories(launcherDir, ec);
    if (ec) {
        return fail(ErrorCode::FileSystemError, "Failed to create launch staging directory: " + ec.message());
    }

    const auto target = launcherDir / fileName;
    const bool targetExists = std::filesystem::exists(target, ec);
    if (!ec && targetExists && std::filesystem::equivalent(source, target, ec) && !ec) {
        return Result<std::filesystem::path>::ok(target);
    }
    ec.clear();

    std::filesystem::copy_file(source, target, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        return fail(ErrorCode::FileSystemError, "Failed to stage updaterExecutable: " + ec.message());
    }

#ifndef _WIN32
    std::filesystem::permissions(target, sourceStatus.permissions(), ec);
    if (ec) {
        return fail(ErrorCode::FileSystemError, "Failed to set permissions on staged updater: " + ec.message());
    }
#endif

    return Result<std::filesystem::path>::ok(target);
}

} // namespace

Result<void> launchApplyProcess(const Config& config, const std::filesystem::path& applyPlanPath,
                                const std::string& applyPlanDigest, ApplyLaunchIntent intent,
                                IProcessLauncher& processLauncher) {
    const auto phase = intent == ApplyLaunchIntent::Rollback ? ErrorPhase::Rollback : ErrorPhase::Apply;
    if (config.updaterExecutable.empty()) {
        return Result<void>::fail({ErrorCode::ApplyLaunchFailed, "updaterExecutable is required", phase});
    }
    if (config.tempDir.empty()) {
        return Result<void>::fail({ErrorCode::ApplyLaunchFailed, "tempDir is required", phase});
    }
    if (!util::isLowerHexSha256(applyPlanDigest)) {
        return Result<void>::fail({ErrorCode::ApplyLaunchFailed, "A valid apply-plan digest is required", phase});
    }
    if (!detail::validProcessWaitTimeout(config.applyWaitTimeout)) {
        return Result<void>::fail({ErrorCode::ApplyLaunchFailed, "applyWaitTimeout is outside the safe range", phase});
    }

    auto launcherExecutable = prepareLauncherCopy(config, phase);
    if (!launcherExecutable) {
        return Result<void>::fail(launcherExecutable.error());
    }

    ProcessLaunchRequest request;
    request.executable = launcherExecutable.value();
    request.workingDirectory = config.installDir;
    request.detached = true;
    request.arguments = {"--plan",         util::pathToUtf8(applyPlanPath),
                         "--plan-sha256",  applyPlanDigest,
                         "--install-root", util::pathToUtf8(config.installDir),
                         "--pid",          std::to_string(currentProcessId()),
                         "--wait",         std::to_string(config.applyWaitTimeout.count())};
    if (intent == ApplyLaunchIntent::Rollback) {
        request.arguments.push_back("--rollback");
    }
    auto launched = processLauncher.launch(request);
    if (!launched) {
        return Result<void>::fail(detail::withErrorPhase(launched.error(), phase));
    }
    return launched;
}

} // namespace autoupdater
