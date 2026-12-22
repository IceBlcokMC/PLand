#pragma once
#include "pland/scripting/pch.h"

#include <ll/api/Expected.h>


namespace land::scripting {

using TrackedExportObject    = jspp::TrackedGlobal<jspp::Object>;
using TrackedExportObjectPtr = std::shared_ptr<TrackedExportObject>;

class InteropHub {
public:
    using Identifier = std::string;

    ~InteropHub();
    InteropHub(InteropHub const&)            = delete;
    InteropHub& operator=(InteropHub const&) = delete;
    InteropHub(InteropHub&&)                 = delete;
    InteropHub& operator=(InteropHub&&)      = delete;

    [[nodiscard]] bool hasExport(Identifier const& identifier) const;                       // global
    [[nodiscard]] bool hasExport(jspp::Engine* engine, Identifier const& identifier) const; // engine-specific

    [[nodiscard]] ll::Expected<>
    registerExportObject(jspp::Engine& engine, Identifier const& identifier, jspp::Local<jspp::Object> const& object);

    bool unregisterExportObject(jspp::Engine& engine, Identifier const& identifier);

    [[nodiscard]] TrackedExportObjectPtr getExportObject(Identifier const& identifier);

    bool clearExports(jspp::Engine* engine);

    void clearAll();

private:
    InteropHub();

    friend class ScriptingBootstrap;

    absl::flat_hash_map<jspp::Engine*, absl::flat_hash_set<std::string>> exports;
    absl::flat_hash_map<Identifier, TrackedExportObjectPtr>              objects;
};


} // namespace land::scripting