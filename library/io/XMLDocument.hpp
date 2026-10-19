#pragma once

#include <libxml/parser.h>

#include <memory>

#include "common/helpers.hpp"

struct XMLDocument : std::unique_ptr<xmlDoc, CDeleter<xmlFreeDoc>> {
  XMLDocument() : unique_ptr(xmlNewDoc(nullptr)) {}

  explicit XMLDocument(xmlDoc* const document_pointer)
      : unique_ptr(document_pointer) {}
};

[[nodiscard]] auto get_root(const XMLDocument& document) -> xmlNode&;

[[nodiscard]] auto make_root(XMLDocument& document, const char* field_name)
    -> xmlNode&;

[[nodiscard]] auto document_to_byte_array(const XMLDocument& document)
    -> QByteArray;

[[nodiscard]] auto xml_bytes_size_is_safe(qsizetype size) -> bool;

[[nodiscard]] auto read_xml_document(const QByteArray& bytes) -> XMLDocument;

[[nodiscard]] auto read_xml_file(const QString& filename) -> XMLDocument;
