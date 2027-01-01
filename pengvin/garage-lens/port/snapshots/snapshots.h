#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include <pengvin_mod.h>
#include <vise.h>

// All dimensions refer to captured vehicle pixels before composing the 720x432 card.
inline constexpr int kSnapshotWidth = 528, kSnapshotHeight = 312;
inline constexpr int kLegacySnapshotWidth = 352, kLegacySnapshotHeight = 208;

void snapshots_set_host(const pengvin_host_api_t* api);
bool snapshots_start(const vise_host_api_v1* api,const char* data_dir);
void snapshots_stop();
void snapshots_enabled(bool enabled);
uint64_t snapshots_revision();
std::shared_ptr<const std::vector<uint32_t>> snapshots_lookup(uint32_t key,uint64_t model);
bool snapshots_key_matches(uint32_t key,uint64_t model);
uint32_t snapshots_resolve_key(uint64_t model,uint32_t preset);
bool snapshots_read(uint64_t address,void* out,size_t size);
std::vector<uint32_t> snapshots_page_keys(uint64_t field);
