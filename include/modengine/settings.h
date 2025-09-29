#pragma once

#include <toml++/toml.h>

#include <variant>
#include <locale>
#include <string>
#include <span>
#include <filesystem>


namespace modengine {

namespace fs = std::filesystem;

class ConfigReader;
template <typename T>
concept ConfigObject = requires(T obj, ConfigReader t)
{
    { obj.from_toml(t) } -> std::same_as<bool>;
};

struct ConfigReaderData {
    toml::table* root;
    const fs::path::value_type* directory_path;
};

class ConfigReader {
private:
    static toml::node* node_at_path(toml::table& root, std::span<const std::string_view> key_sequence) {
        toml::node* container = &root;
    
        for (const auto& key : key_sequence) {
            if (!container->is_table())
                return nullptr;
            auto next = container->as_table()->get(key);
            if (!next) {
                return nullptr;
            }
            container = next;
        }

        return container;
    }

    template <typename T>
    std::optional<T> node_to_val(toml::node* node) const {
        return node->value<T>();
    }

    template <>
    std::optional<fs::path> node_to_val(toml::node* node) const {
        auto fs_path = fs::path(node->value<std::wstring>().value());

        // if we don't have an absolute path, relativize it to the path we loaded configuration from
        if (!fs_path.is_absolute()) {
            fs_path = m_dir_path / fs_path;
        }

        if (!fs::exists(fs_path)) {
            return {};
        }

        return fs_path;
    }

public:
    ConfigReader(toml::table* root_, const std::filesystem::path& rel_path_)
        : m_root(root_)
        , m_dir_path(rel_path_)
    { }

    ConfigReader(const ConfigReaderData& reader_data)
        :
        m_root(reader_data.root),
        m_dir_path(reader_data.directory_path)
    { }

    template <typename T>
    std::optional<T> read_config_option(std::initializer_list<std::string_view> key_sequence)
    {
        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node) {
            return node_to_val<T>(node);
        }

        return std::nullopt;
    }

    template <typename T>
    std::vector<T> read_config_options(std::initializer_list<std::string_view> key_sequence)
    {
        std::vector<T> options;

        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_array()) { 
            for (auto& el : *node->as_array()) {
                auto el_value = node_to_val<T>(&el);
                if (el_value) {
                    options.push_back(*el_value);
                }
            }
        }

        return options;
    }

    template <ConfigObject T>
    std::vector<T> read_config_objects(std::initializer_list<std::string_view> key_sequence)
    {
        std::vector<T> results;

        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_array_of_tables()) {
            auto array = node->as_array();
            for (auto& obj_node : *array) {
                auto obj = T();
                auto reader = ConfigReader(obj_node.as_table(), m_dir_path);

                if (obj.from_toml(reader)) {
                    results.push_back(obj);
                }
            }
        }

        return results;
    }

    template <ConfigObject T>
    T read_config_object(std::initializer_list<std::string_view> key_sequence) {
        auto obj = T();
        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_table()) {
            auto reader = ConfigReader(node->as_table(), m_dir_path);
            obj.from_toml(reader);
        }
        return obj;
    }

private:
    toml::table* m_root;
    std::filesystem::path m_dir_path;
};

class Settings {
    friend class SettingsLoader;
    friend class ModEngineExtensionConnectorV1;
    friend class ModEngineExtensionConnectorV2;
public:
    Settings()
        : m_config()
    {
    }

    inline const fs::path& modengine_install_path() const
    {
        return m_modengine_install_path;
    }

    inline const fs::path& modengine_local_path() const
    {
        return m_modengine_local_path;
    }

    inline const fs::path& game_path() const
    {
        return m_game_path;
    }

    inline const fs::path& modengine_data_path() const
    {
        return m_modengine_data_path;
    }

    inline ConfigReader get_config_reader()
    {
        return ConfigReader(&m_config, m_modengine_local_path);
    }

private:
    toml::table m_config;
    fs::path m_modengine_data_path;
    fs::path m_modengine_install_path;
    fs::path m_modengine_local_path;
    fs::path m_game_path;
};

}
