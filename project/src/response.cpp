#include "response.h"
#include "field_traits.h"

#include <algorithm>
#include <cctype>
#include <print>
#include <string>
#include <utility>

#include "fields.h"

namespace nano_edr {

namespace {

bool IsSystemPath(const std::string& path) {
    auto lower = [](std::string s) {
        for (char& c : s) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return s;
    };
    const std::string p = lower(path);
    return p.starts_with("c:\\windows\\") || p.starts_with("c:\\program files");
}

std::string GetReason(const std::string& rule_id, const std::string& suffix = "") {
    return suffix.empty() ? rule_id : rule_id + ", " + suffix;
}

}  // namespace

// --- ResponsePlanner -------------------------------------------------------

ResponsePlanner::ResponsePlanner(const EntityModel* model,
                                 std::string quarantine_dir)
    : model_(model), quarantine_dir_(std::move(quarantine_dir)) {}

std::string ResponsePlanner::QuarantinePath(const std::string& path,
                                            const std::string& pid) const {
    if (quarantine_dir_.empty() || path.empty()) {
        return "";
    }
    const std::size_t pos = path.find_last_of("\\/");
    const std::string filename = (pos == std::string::npos) ? path : path.substr(pos + 1);
    return quarantine_dir_ + "\\" + pid + "-" + filename;
}

ResponsePlan ResponsePlanner::Plan(const Detection& detection) const {
    ResponsePlan plan;
    if (!model_) {
        return plan;
    }
    auto add_action = [&](ActionKind kind, const std::string& target,
                          const std::string& to, const std::string& reason) {
        if (target.empty()) {
            return;
        }
        Action act;
        act.kind = kind;
        act.reason = GetReason(detection.rule, reason);
        if (kind == ActionKind::kKillProcess) {
            act.pid = target;
            const ProcessRecord* process = model_->FindProcess(target);
            if (process) {
                act.expected_start = process->start;
            }
        } else {
            act.path = target;
            act.to = to;
        }
        plan.Add(std::move(act));
    };
    for (const std::string& action : detection.actions) {
        if (action == "kill_process") {
            const std::vector<std::string> tree = model_->GetProcessTree(detection.pid);
            for (auto it = tree.rbegin(); it != tree.rend(); ++it) {
                if (*it == detection.pid) {
                    add_action(ActionKind::kKillProcess, *it, "", "");
                } else {
                    add_action(ActionKind::kKillProcess, *it, "", "потомок " + detection.pid);
                }
            }
        } else if (action == "quarantine_source") {
            const FileRecord* source = model_->FindSpawnSource(detection.pid);
            if (source && !source->path.empty() && !IsSystemPath(source->path)) {
                const std::string to = QuarantinePath(source->path, detection.pid);
                if (!to.empty()) {
                    add_action(ActionKind::kQuarantineFile, source->path, to, "источник запуска");
                }
            }
        } else if (action == "quarantine_image") {
            const ProcessRecord* process = model_->FindProcess(detection.pid);
            if (process && !process->image.empty() && !IsSystemPath(process->image)) {
                const std::string to = QuarantinePath(process->image, detection.pid);
                if (!to.empty()) {
                    add_action(ActionKind::kQuarantineFile, process->image, to, "образ процесса");
                }
            }
        } else if (action == "delete_dropped") {
            const std::vector<std::string> tree = model_->GetProcessTree(detection.pid);
            for (const std::string& pid : tree) {
                const std::vector<std::string> files = model_->GetFilesCreatedBy(pid, true);
                for (const std::string& path : files) {
                    if (!IsSystemPath(path)) {
                        add_action(ActionKind::kDeleteFile, path, "", "принесён " + pid);
                    }
                }
            }
        } else if (action == "delete_evidence") {
            for (const auto& event : detection.evidence) {
                std::string path;
                if (event->event_type() == EventType::kFileMove) {
                    const std::string* to_value = FindField(*event, "to");
                    if (to_value) {
                        path = *to_value;
                    }
                } else {
                    const std::string* path_value = FindField(*event, "path");
                    if (path_value) {
                        path = *path_value;
                    }
                }
                if (!path.empty() && !IsSystemPath(path)) {
                    add_action(ActionKind::kDeleteFile, path, "", "файл из детекта");
                }
            }
        }
    }
    return plan;
}

// --- Responder -------------------------------------------------------------

Responder::Responder(OsHandle* os, bool dry_run)
    : os_(os), dry_run_(dry_run) {}

void Responder::Execute(const ResponsePlan& plan) {
    stats_.planned += plan.size();
    for (const Action& action : plan.actions()) {
        if (action.kind != ActionKind::kKillProcess) {
            continue;
        }
        if (!done_.insert(action.target()).second) {
            ++stats_.skipped_repeat;
            continue;
        }
        if (dry_run_ || !os_) {
            std::print("[PLAN] {}\n", ToString(action));
        } else {
            Kill(action);
        }
    }
    for (const Action& action : plan.actions()) {
        if (action.kind == ActionKind::kKillProcess) {
            continue;
        }
        if (!done_.insert(action.target()).second) {
            ++stats_.skipped_repeat;
            continue;
        }
        if (dry_run_ || !os_) {
            std::print("[PLAN] {}\n", ToString(action));
        } else if (action.kind == ActionKind::kQuarantineFile) {
            MoveToQuarantine(action);
        } else if (action.kind == ActionKind::kDeleteFile) {
            Delete(action);
        }
    }
}

}  // namespace nano_edr
