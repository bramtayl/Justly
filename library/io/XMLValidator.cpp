#include "io/XMLValidator.hpp"

namespace {

// libxml2 2.12 made the error const
#if LIBXML_VERSION >= 21200
using XMLErrorPointer = const xmlError*;
#else
using XMLErrorPointer = xmlError*;
#endif

void keep_first_error(void* const first_error_pointer,
                      const XMLErrorPointer error_pointer) {
  auto& first_error =
      *static_cast<std::optional<QString>*>(first_error_pointer);
  if (first_error.has_value() || error_pointer == nullptr) {
    return;
  }
  const auto& error = *error_pointer;
  first_error = QString("line %1: %2")
                    .arg(error.line)
                    .arg(QString::fromUtf8(error.message).trimmed());
}

}  // namespace

auto validate_against_schema(XMLValidator& validator, XMLDocument& document)
    -> int {
  return xmlSchemaValidateDoc(validator.context.get(), document.get());
}

auto get_schema_error(XMLValidator& validator, XMLDocument& document)
    -> std::optional<QString> {
  std::optional<QString> first_error;
  auto* const context = validator.context.get();
  xmlSchemaSetValidStructuredErrors(context, keep_first_error, &first_error);
  const auto result = xmlSchemaValidateDoc(context, document.get());
  xmlSchemaSetValidStructuredErrors(context, nullptr, nullptr);
  if (result == 0) {
    return std::nullopt;
  }
  // a negative result is an internal error, without a message
  return first_error.value_or(QString());
}
