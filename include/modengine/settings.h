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
concept ConfigObject = std::default_initializable<T> && requires(T obj, ConfigReader t)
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
    std::optional<T> node_to_val(toml::node& node) const {
        return node.value<T>();
    }

    template <>
    std::optional<fs::path> node_to_val(toml::node& node) const {
        if (const auto path_string = node.value<std::wstring>(); path_string) {
            fs::path fs_path = *path_string;

            // if we don't have an absolute path, relativize it to the path we loaded configuration from
            if (!fs_path.is_absolute()) {
                fs_path = m_dir_path / fs_path;
            }
            
            if (!fs::exists(fs_path)) {
                return std::nullopt;
            }
            
            return fs_path;
        }

        return std::nullopt;
    }

    template <typename T>
    inline std::optional<T> config_option_from_node(toml::node& node) {
        return node_to_val<T>(node);
    }

    template <ConfigObject T>
    std::optional<T> config_object_from_node(toml::node& node) {
        auto obj = T();
        auto reader = ConfigReader(node.as_table(), m_dir_path);

        if (obj.from_toml(reader)) {
            return obj;
        }
        return std::nullopt;
    }


    template <size_t I, typename Val, typename ... RestVals>
    void read_array_values_rec(toml::array* arr, Val&& out_val, RestVals&& ... rest_vals) {
        using T = std::remove_cvref_t<Val>;
        out_val = config_option_from_node<T>(arr->at(I)).value_or(T());
        if constexpr (sizeof...(rest_vals) > 0) {
            read_array_values_rec<I + 1>(arr, std::forward<RestVals>(rest_vals)...);
        }
    }

    template <typename T> // requires tuple-like<T>
    std::optional<T> config_option_combination_from_node(toml::node& node) {
        auto arr_node = node.as_array();
        if (arr_node->size() == std::tuple_size<T>::value) {
            auto comb = T();
            std::apply([this, arr = arr_node]<typename... Ts>(Ts&&... values) {
                read_array_values_rec<0>(arr, std::forward<Ts>(values)...);
            }, comb);
            return comb;
        }

        return std::nullopt;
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
    std::optional<T> read_config_option(std::initializer_list<std::string_view> key_sequence) {
        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node) {
            return config_option_from_node<T>(*node);
        }
        return std::nullopt;
    }

    template <typename T>
    std::vector<T> read_config_options(std::initializer_list<std::string_view> key_sequence) {
        std::vector<T> options;

        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_array()) { 
            for (auto& opt_node : *node->as_array()) {
                if (auto opt = config_option_from_node<T>(opt_node); opt) {
                    options.push_back(std::move(*opt));
                }
            }
        }

        return options;
    }

    template <ConfigObject T>
    std::optional<T> read_config_object(std::initializer_list<std::string_view> key_sequence) {
        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_table()) {
            return config_object_from_node<T>(*node);
        }
        return std::nullopt;
    }

    template <ConfigObject T>
    std::vector<T> read_config_objects(std::initializer_list<std::string_view> key_sequence) {
        std::vector<T> objects;

        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_array_of_tables()) {
            for (auto& obj_node : *node->as_array()) {
                if (auto obj = config_object_from_node<T>(obj_node); obj) {
                    objects.push_back(std::move(*obj));
                }
            }
        }

        return objects;
    }

    template <typename T> // requires tuple-like<T>
    std::optional<T> read_config_option_combination(std::initializer_list<std::string_view> key_sequence) {
        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_array()) {
            return config_option_combination_from_node<T>(*node);
        }
        return std::nullopt;
    }

    template <typename T> // requires tuple-like<T>
    std::vector<T> read_config_option_combinations(std::initializer_list<std::string_view> key_sequence) {
        std::vector<T> combs;

        auto node = node_at_path(*m_root, std::span(key_sequence.begin(), key_sequence.end()));
        if (node && node->is_array()) {
            for (auto& comb_node : *node->as_array()) {
                if (comb_node.is_array()) {
                    if (auto comb = config_option_combination_from_node<T>(comb_node); comb) {
                        combs.push_back(std::move(*comb));
                    }
                }
            }
        }

        return combs;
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
