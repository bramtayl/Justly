#pragma once

#include <QtCore/QByteArray>
#include <optional>

// the uncompressed contents of the file named entry_name in a zip archive, or
// nullopt if zip isn't a zip archive or doesn't have that file. Reads stored
// and deflated files, not zip64 or encrypted ones
[[nodiscard]] auto read_zip_entry(const QByteArray& zip,
                                  const QByteArray& entry_name)
    -> std::optional<QByteArray>;
