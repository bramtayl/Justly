#include "io/zip_reader.hpp"

#include <zlib.h>

#include "io/XMLDocument.hpp"

namespace {

const quint32 END_SIGNATURE = 0x06054b50;
const quint32 CENTRAL_SIGNATURE = 0x02014b50;
const quint32 LOCAL_SIGNATURE = 0x04034b50;
const qsizetype END_SIZE = 22;
const qsizetype MAX_COMMENT_SIZE = 0xFFFF;
const qsizetype CENTRAL_SIZE = 46;
const qsizetype LOCAL_SIZE = 30;
const int STORED = 0;
const int DEFLATED = 8;
const auto BITS_PER_BYTE = 8;

// little-endian unsigned integers, or nullopt past the end
auto read_number(const QByteArray& bytes, const qsizetype position,
                 const int size) -> std::optional<quint32> {
  if (position < 0 || position + size > bytes.size()) {
    return std::nullopt;
  }
  quint32 number = 0;
  for (auto index = size - 1; index >= 0; --index) {
    number = (number << BITS_PER_BYTE) |
             static_cast<quint8>(bytes.at(position + index));
  }
  return number;
}

auto read_16(const QByteArray& bytes, const qsizetype position)
    -> std::optional<quint32> {
  return read_number(bytes, position, 2);
}

auto read_32(const QByteArray& bytes, const qsizetype position)
    -> std::optional<quint32> {
  return read_number(bytes, position, 4);
}

auto find_end_record(const QByteArray& zip) -> std::optional<qsizetype> {
  const auto last_start = zip.size() - END_SIZE;
  const auto first_start =
      std::max(qsizetype{0}, last_start - MAX_COMMENT_SIZE);
  for (auto position = last_start; position >= first_start; --position) {
    if (read_32(zip, position) == END_SIGNATURE) {
      return position;
    }
  }
  return std::nullopt;
}

auto inflate_raw(const QByteArray& compressed,
                 const quint32 uncompressed_size)
    -> std::optional<QByteArray> {
  if (!xml_bytes_size_is_safe(uncompressed_size)) {
    return std::nullopt;
  }
  QByteArray uncompressed(static_cast<qsizetype>(uncompressed_size),
                          Qt::Uninitialized);
  z_stream stream{};
  // negative window bits: raw deflate data, without a zlib header
  if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
    return std::nullopt;
  }
  // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast)
  stream.next_in =
      reinterpret_cast<Bytef*>(const_cast<char*>(compressed.constData()));
  stream.avail_in = static_cast<uInt>(compressed.size());
  stream.next_out = reinterpret_cast<Bytef*>(uncompressed.data());
  // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast)
  stream.avail_out = static_cast<uInt>(uncompressed.size());
  const auto result = inflate(&stream, Z_FINISH);
  const auto total_out = stream.total_out;
  inflateEnd(&stream);
  if (result != Z_STREAM_END || total_out != uncompressed_size) {
    return std::nullopt;
  }
  return uncompressed;
}

}  // namespace

auto read_zip_entry(const QByteArray& zip, const QByteArray& entry_name)
    -> std::optional<QByteArray> {
  const auto maybe_end = find_end_record(zip);
  if (!maybe_end.has_value()) {
    return std::nullopt;
  }
  const auto end = *maybe_end;
  const auto maybe_entries = read_16(zip, end + 10);
  const auto maybe_directory = read_32(zip, end + 16);
  if (!maybe_entries.has_value() || !maybe_directory.has_value()) {
    return std::nullopt;
  }
  auto position = static_cast<qsizetype>(*maybe_directory);
  for (quint32 entry = 0; entry < *maybe_entries; ++entry) {
    if (read_32(zip, position) != CENTRAL_SIGNATURE) {
      return std::nullopt;
    }
    const auto method = read_16(zip, position + 10);
    const auto compressed_size = read_32(zip, position + 20);
    const auto uncompressed_size = read_32(zip, position + 24);
    const auto name_size = read_16(zip, position + 28);
    const auto extra_size = read_16(zip, position + 30);
    const auto comment_size = read_16(zip, position + 32);
    const auto local_position = read_32(zip, position + 42);
    if (!method.has_value() || !compressed_size.has_value() ||
        !uncompressed_size.has_value() || !name_size.has_value() ||
        !extra_size.has_value() || !comment_size.has_value() ||
        !local_position.has_value() ||
        position + CENTRAL_SIZE + *name_size > zip.size()) {
      return std::nullopt;
    }
    if (zip.mid(position + CENTRAL_SIZE, *name_size) == entry_name) {
      const auto local = static_cast<qsizetype>(*local_position);
      const auto local_name_size = read_16(zip, local + 26);
      const auto local_extra_size = read_16(zip, local + 28);
      if (read_32(zip, local) != LOCAL_SIGNATURE ||
          !local_name_size.has_value() || !local_extra_size.has_value()) {
        return std::nullopt;
      }
      const auto data_position =
          local + LOCAL_SIZE + *local_name_size + *local_extra_size;
      if (data_position + *compressed_size > zip.size()) {
        return std::nullopt;
      }
      const auto data = zip.mid(data_position, *compressed_size);
      if (*method == STORED) {
        if (*compressed_size != *uncompressed_size) {
          return std::nullopt;
        }
        return data;
      }
      if (*method == DEFLATED) {
        return inflate_raw(data, *uncompressed_size);
      }
      return std::nullopt;
    }
    position += CENTRAL_SIZE + *name_size + *extra_size + *comment_size;
  }
  return std::nullopt;
}
