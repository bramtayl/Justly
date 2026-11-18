#include "io/XMLDocument.hpp"

#include "io/xml_helpers.hpp"

auto get_root(const XMLDocument& document) -> xmlNode& {
  return get_reference(xmlDocGetRootElement(document.get()));
}

auto make_root(XMLDocument& document, const char* field_name) -> xmlNode& {
  xmlDocSetRootElement(document.get(),
                       xmlNewNode(nullptr, c_string_to_xml_string(field_name)));
  return get_root(document);
}

auto document_to_byte_array(const XMLDocument& document) -> QByteArray {
  xmlChar* char_buffer_pointer = nullptr;
  auto buffer_size = 0;
  xmlDocDumpFormatMemory(document.get(), &char_buffer_pointer, &buffer_size,
                         1);
  const XMLString char_buffer(char_buffer_pointer);
  return {
      reinterpret_cast<  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
          const char*>(char_buffer.get()),
      buffer_size};
}

auto xml_bytes_size_is_safe(qsizetype size) -> bool {
  return size <= static_cast<qsizetype>(std::numeric_limits<int>::max());
}

auto read_xml_document(const QByteArray& bytes) -> XMLDocument {
  if (!xml_bytes_size_is_safe(bytes.size())) {
    return XMLDocument(nullptr);
  }
  return XMLDocument(xmlReadMemory(
      bytes.constData(), static_cast<int>(bytes.size()), nullptr, nullptr, 0));
}

auto read_xml_file(const QString& filename) -> XMLDocument {
  return XMLDocument(xmlReadFile(filename.toStdString().c_str(), nullptr, 0));
}
