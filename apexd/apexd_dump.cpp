/*
 * Copyright (C) 2018 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define LOG_TAG "apexd-dump"

#include <libdm/dm.h>

#include <iostream>
#include <print>
#include <sstream>
#include <string>
#include <vector>

#include "apex_constants.h"
#include "apexd.h"
#include "apexd_session.h"

#include <android-base/strings.h>

namespace android::apex {

namespace {

std::string JoinValues(const auto& values) {
  std::ostringstream s;
  for (const auto& value : values) {
    s << value << ",";
  }
  std::string result = s.str();
  if (!result.empty()) {
    result.pop_back();
  }
  return result;
}

void DumpConfig(std::ostream& out) {
  const auto& config = GetConfig();
  out << std::boolalpha;
  out << "config:";
  out << " file_backed_mount=" << config.file_backed_mount;
  out << " mount_before_data=" << config.mount_before_data;
  out << " uses_pinned_apex=" << config.uses_pinned_apex;
  out << "\n";
}

void DumpSessions(std::ostream& out) {
  auto manager = ApexSessionManager::Create(GetSessionsDir());
  for (const auto& session : manager->GetSessions()) {
    out << "session:";
    out << " id=" << session.GetId();
    out << " state=" << SessionState_State_Name(session.GetState());
    if (!session.GetChildSessionIds().empty()) {
      out << " child_session_ids=" << JoinValues(session.GetChildSessionIds());
    }
    out << " build_fingerprint=" << session.GetBuildFingerprint();
    out << " apex_names=" << JoinValues(session.GetApexNames());
    if (session.HasRollbackEnabled()) {
      out << " rollback_enabled=true";
    }
    if (session.IsRollback()) {
      out << " is_rollback=true";
      out << " rollback_id=" << session.GetRollbackId();
    }
    if (!session.GetCrashingNativeProcess().empty()) {
      out << " crashing_native_process=" << session.GetCrashingNativeProcess();
    }
    if (!session.GetErrorMessage().empty()) {
      out << " error_message=" << session.GetErrorMessage();
    }
    if (!session.GetApexImages().empty()) {
      out << " apex_images=" << JoinValues(session.GetApexImages());
    }
    out << " dir=" << session.GetSessionDir();
    out << "\n";
  }
}

void DumpMounts(std::ostream& out) {
  auto& dm = dm::DeviceMapper::Instance();
  auto dump_dm = [&](const std::string& type, const std::string& name) {
    std::string path;
    if (!dm.GetDmDevicePathByName(name, &path)) {
      path = "(err)";
    }
    out << android::base::StrCat(" ", type, "=", path, "(", name, ")");
  };

  MountedApexDatabase db;
  db.PopulateFromMounts();
  db.ForallMountedApexes([&](auto, const auto& data, auto) {
    out << "mount:";
    out << " mount_point=" << data.mount_point;
    if (!data.verity_name.empty()) dump_dm("verity", data.verity_name);
    if (!data.linear_name.empty()) dump_dm("linear", data.linear_name);
    if (!data.loop_name.empty()) out << " loop=" << data.loop_name;
    out << " apex=" << data.full_path;
    out << " fs=";
    auto apex_file = ApexFile::Open(data.full_path);
    if (apex_file.has_value() && apex_file->GetFsType().has_value()) {
      out << apex_file->GetFsType().value();
    } else {
      out << "(err)";
    }
    out << "\n";
  });
}

}  // namespace

struct DumpOption {
  std::string name;
  std::function<void(std::ostream&)> fn;
};

int OnDump(const std::vector<std::string>& args) {
  auto options = std::vector<DumpOption>{
      {"config", &DumpConfig},
      {"sessions", &DumpSessions},
      {"mounts", &DumpMounts},
  };

  if (args.empty()) {
    // Dump all
    for (const auto& option : options) {
      option.fn(std::cout);
    }
  } else {
    for (const auto& arg : args) {
      for (const auto& option : options) {
        if (arg == option.name) {
          option.fn(std::cout);
          break;
        }
      }
    }
  }

  // TODO(b/432328407)
  // repository
  // images
  // metadata
  // flags
  return 0;
}

}  // namespace android::apex