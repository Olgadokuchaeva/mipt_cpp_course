#include "rule.h"
#include "entity_model.h"

#include <utility>
#include <algorithm>

namespace nano_edr {

RuleBase::RuleBase(const std::string& id, Severity severity)
    : id_(id), severity_(severity) {}


void RuleBase::AddAction(const std::string& action) {
    actions_.push_back(action);
}


MatchRule::MatchRule(const std::string& id, Severity severity)
    : RuleBase(id, severity) {}


void MatchRule::AddCondition(std::unique_ptr<ICondition> condition) {
    conditions_.push_back(std::move(condition));
}


bool MatchRule::Check(const Event& event) {
    if (!std::ranges::all_of(conditions_, [&event](const auto& c) { return c->Matches(event);})) {
        return false;
    }
    CountHit();
    return true;
}

SequenceRule::SequenceRule(const std::string& id, Severity severity, uint64_t window_ms)
    : RuleBase(id, severity), window_ms_(window_ms) {}


void SequenceRule::SetFirst(std::unique_ptr<ICondition> condition) {
    first_ = std::move(condition);
}


void SequenceRule::SetSecond(std::unique_ptr<ICondition> condition) {
    second_ = std::move(condition);
}

bool SequenceRule::Linked(const Pending& first, const Event& second) const {
    if (child_of_prev_) {
        if (model_ == nullptr) {
            return false;
        }
        const ProcessRecord* p = model_->FindProcess(second.pid());
        if (p == nullptr) {
            return false;
        }
        return p->ppid == first.pid;
    }
    if (same_pid_) {
        return first.pid == second.pid();
    } 
    return true;
}


bool SequenceRule::Check(const Event& event) {
    if (!first_ || !second_) {
        return false;
    }
    const uint64_t now = event.ts().ms;
    std::erase_if(pending_, [now, this](const Pending& p) { return now - p.ts_ms > window_ms_;});
    if (second_->Matches(event)) {
        auto it = std::ranges::find_if(pending_, [this, &event](const Pending& p) {
            return Linked(p, event);
        });
        if (it != pending_.end()) {
            pending_.erase(it);
            CountHit();
            return true;
        }
    }
    if (first_->Matches(event)) {
        pending_.push_back({now, event.pid()});
    }
    return false;
}

LambdaRule::LambdaRule(const std::string& id, Severity severity, Predicate predicate)
    : RuleBase(id, severity), predicate_(std::move(predicate)) {}

bool LambdaRule::Check(const Event& event) {
    if (!predicate_) {
        return false;
    }
    if (predicate_(event)) {
        CountHit();
        return true;
    }
    return false;
}

}  // namespace nano_edr