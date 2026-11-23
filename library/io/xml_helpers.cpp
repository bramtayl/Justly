#include "io/xml_helpers.hpp"

auto c_string_to_xml_string(const char* text) -> const xmlChar* {
  return reinterpret_cast<  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
      const xmlChar*>(text);
}

auto xml_string_to_string(const xmlChar* text) -> std::string {
  return {
      reinterpret_cast<  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
          const char*>(text)};
}

auto get_xml_name(const xmlNode& node) -> std::string {
  return xml_string_to_string(node.name);
}

auto get_content(const xmlNode& node) -> std::string {
  const XMLString content{xmlNodeGetContent(&node)};
  Q_ASSERT(content.get() != nullptr);
  return xml_string_to_string(content.get());
}

auto get_qstring_content(const xmlNode& node) -> QString {
  return QString::fromStdString(get_content(node));
}

auto get_maybe_attribute(const xmlNode& node, const char* const attribute_name)
    -> std::optional<std::string> {
  const XMLString value{
      xmlGetProp(&node, c_string_to_xml_string(attribute_name))};
  if (value == nullptr) {
    return std::nullopt;
  }
  return xml_string_to_string(value.get());
}

auto string_to_maybe_int(const std::string& content) -> std::optional<int> {
  try {
    return std::stoi(content);
  } catch (const std::out_of_range&) {
    return std::nullopt;
  }
}

auto xml_to_int(const xmlNode& element) -> int {
  const auto maybe_int = string_to_maybe_int(get_content(element));
  Q_ASSERT(maybe_int.has_value());
  return maybe_int.value_or(0);
}

auto get_new_child(xmlNode& node, const char* const field_name) -> xmlNode& {
  return get_reference(
      xmlNewChild(&node, nullptr, c_string_to_xml_string(field_name), nullptr));
}

void set_xml_string(xmlNode& node, const char* const field_name,
                    const std::string& contents) {
  auto* result =
      xmlNewTextChild(&node, nullptr, c_string_to_xml_string(field_name),
                      c_string_to_xml_string(contents.c_str()));
  Q_ASSERT(result != nullptr);
}

void set_xml_int(xmlNode& node, const char* const field_name, int value) {
  set_xml_string(node, field_name, std::to_string(value));
}

void maybe_add_int_to_xml(xmlNode& node, const char* const field_name,
                          const int value, const int default_value) {
  if (value != default_value) {
    set_xml_int(node, field_name, value);
  }
}
