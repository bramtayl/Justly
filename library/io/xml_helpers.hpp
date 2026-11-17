#pragma once

#include <libxml/parser.h>

#include <memory>
#include <optional>
#include <string>

#include "common/helpers.hpp"

// xmlFree is a function pointer variable, so it can't be a template argument
inline void free_xml_string(xmlChar* const text) { xmlFree(text); }

using XMLString = std::unique_ptr<xmlChar, CDeleter<free_xml_string>>;

[[nodiscard]] auto c_string_to_xml_string(const char* text) -> const xmlChar*;

[[nodiscard]] auto xml_string_to_string(const xmlChar* text) -> std::string;

[[nodiscard]] auto get_xml_name(const xmlNode& node) -> std::string;

[[nodiscard]] auto get_content(const xmlNode& node) -> std::string;

[[nodiscard]] auto get_qstring_content(const xmlNode& node) -> QString;

// nullopt if node doesn't have the attribute
[[nodiscard]] auto get_maybe_attribute(const xmlNode& node,
                                       const char* attribute_name)
    -> std::optional<std::string>;

// nullopt if content overflows int, rather than letting std::stoi throw
[[nodiscard]] auto string_to_maybe_int(const std::string& content)
    -> std::optional<int>;

[[nodiscard]] auto xml_to_int(const xmlNode& element) -> int;

[[nodiscard]] auto get_new_child(xmlNode& node, const char* field_name)
    -> xmlNode&;

void set_xml_string(xmlNode& node, const char* field_name,
                    const std::string& contents);

void set_xml_int(xmlNode& node, const char* field_name, int value);

void maybe_add_int_to_xml(xmlNode& node, const char* field_name, int value,
                          int default_value);
