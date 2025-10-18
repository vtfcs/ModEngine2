#include "script_host.h"

#include <spdlog/spdlog.h>
#include <fstream>

using namespace spdlog;

namespace fs = std::filesystem;

namespace modengine {

ScriptHost::ScriptHost()
{
    m_state = luaL_newstate();

    if (!m_state) {
        throw std::runtime_error("Unable to initialize Lua state");
    }

    luaL_openlibs(m_state);
}

ScriptHost::~ScriptHost()
{
    lua_close(m_state);
}

sol::state_view ScriptHost::get_state()
{
    return sol::state_view(m_state);
}

void ScriptHost::evaluate(const std::string_view& text)
{
    auto state = sol::state_view(m_state);

    state.script(text);
}

void ScriptHost::load_script(const fs::path& path)
{
    std::unique_lock writer(m_script_lock);
    std::erase_if(m_script_callbacks, [&path](const auto& item) {
        auto const& [_, cb] = item;
        return cb.script == path;
    });

    sol::state_view state(m_state);
    sol::environment loader_env(state, sol::create, state.globals());

    info(L"Loading script from {}", path.wstring());

    loader_env["register_callback"] = [pt = path, scb = &m_script_callbacks](std::string name, sol::function fn) {
        info(L"Registered {} callback for {}", std::wstring(name.begin(), name.end()), pt.wstring());
        scb->emplace(std::move(name), ScriptCallback { std::move(fn), std::move(pt) });
    };

    std::ifstream script_stream(path);
    std::ostringstream script_buffer;
    script_buffer << script_stream.rdbuf();

    state.script(script_buffer.view(), loader_env);
    m_script_update_times[path] = fs::last_write_time(path);
}

void ScriptHost::load_scripts(const std::vector<fs::path>& script_roots)
{
    for (auto& root : script_roots) {
        info(L"Searching for scripts in root: {}", root.wstring());

        for (auto& candidate : fs::recursive_directory_iterator(root)) {
            auto& candidate_path = candidate.path();

            if (candidate_path.extension() != ".lua") {
                continue;
            }

            load_script(candidate_path);
        }
    }
}

void ScriptHost::reload()
{
    using namespace std::chrono_literals;

    while (m_reloading) {
        for (const auto& [path, time] : m_script_update_times) {
            auto last_update = fs::last_write_time(path);
            if ((last_update - time) > 2s) {
                debug(L"{} has changed, reloading", path.wstring());

                load_script(path);
            }
        }

        std::this_thread::sleep_for(1000ms);
    }
}

void ScriptHost::run_callbacks(const std::string& name)
{
    std::shared_lock reader(m_script_lock);

    for (auto [it, end] = m_script_callbacks.equal_range(name); it != end; ++it) {
        it->second.fn();
    }
}

void ScriptHost::start_reload()
{
    if (m_reloading) {
        warn("Already reloading scripts");
        return;
    }

    m_reloading = true;
    m_reload_thread = std::thread(&ScriptHost::reload, this);
}

void ScriptHost::stop_reload()
{
    m_reloading = false;
    m_reload_thread.join();
}

}
