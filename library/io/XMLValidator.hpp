#pragma once

#include <libxml/xmlschemas.h>

#include <QtCore/QString>
#include <memory>
#include <optional>

#include "io/XMLDocument.hpp"

struct XMLParserContext
    : std::unique_ptr<_xmlSchemaParserCtxt, CDeleter<xmlSchemaFreeParserCtxt>> {
  explicit XMLParserContext(const char* filename)
      : unique_ptr(xmlSchemaNewParserCtxt(filename)) {}
};

struct XMLSchema : std::unique_ptr<_xmlSchema, CDeleter<xmlSchemaFree>> {
  explicit XMLSchema(const XMLParserContext& context)
      : unique_ptr(xmlSchemaParse(context.get())) {}
};

struct XMLValidationContext
    : std::unique_ptr<_xmlSchemaValidCtxt, CDeleter<xmlSchemaFreeValidCtxt>> {
  explicit XMLValidationContext(XMLSchema& schema)
      : unique_ptr(xmlSchemaNewValidCtxt(schema.get())) {}
};

struct XMLValidator {
  XMLSchema xml_schema;
  XMLValidationContext context;
  explicit XMLValidator(const char* filename)
      : xml_schema(
            XMLParserContext(get_share_file(filename).toStdString().c_str())),
        context(xml_schema) {}
};

// 0 if document matches the validator's schema
[[nodiscard]] auto validate_against_schema(XMLValidator& validator,
                                           XMLDocument& document) -> int;

// the first way document doesn't match the validator's schema, with its line,
// or nullopt if it matches
[[nodiscard]] auto get_schema_error(XMLValidator& validator,
                                    XMLDocument& document)
    -> std::optional<QString>;
