#pragma once
#include <cstddef>
#include <string>
#include "group.hpp"

namespace groupstore {
struct BranchOrigin {
    bool known = false;
    std::string sourceName; // immediate parent's filename, without directories
    int week = 0;
    long long revision = 0;
};
bool branchOrigin(const std::string& path, BranchOrigin& out, std::string& error);
bool create(const std::string& path, const group::State& state, std::string& error);
bool load(const std::string& path, group::State& state, std::string& error);
bool save(const std::string& path, const group::State& state, long long expectedRevision,
          std::string& error, const group::State* original = nullptr);
bool fork(const std::string& source, const std::string& newPath, std::string& error,
          long long expectedRevision = -1, const group::State* original = nullptr);
// Copy a closed database without changing its ancestry or migrating the original.
bool importSnapshot(const std::string& source, const std::string& newPath, std::string& error);
bool importLegacy(const std::string& oldPath, const std::string& newPath, std::string& error);
bool reports(const std::string& path, int firstWeek, std::size_t limit, std::vector<group::Report>& page, std::string& error);
bool ledgerPage(const std::string& path, long long offset, std::size_t limit, std::vector<group::Ledger>& page, std::string& error);
bool auditPage(const std::string& path, long long offset, std::size_t limit, std::vector<group::Audit>& page, std::string& error);
bool contract(const std::string& path, int id, group::Contract& contract, std::string& error);
bool payable(const std::string& path, int id, group::Payable& bill, bool& outstanding, std::string& error);
}
