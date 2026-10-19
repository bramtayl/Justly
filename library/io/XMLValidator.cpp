#include "io/XMLValidator.hpp"

auto validate_against_schema(XMLValidator& validator, XMLDocument& document)
    -> int {
  return xmlSchemaValidateDoc(validator.context.get(), document.get());
}
