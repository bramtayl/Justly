#include "io/measure_order.hpp"

#include <QtCore/QRegularExpression>
#include <algorithm>

#include "io/XMLChildren.hpp"

namespace {

// the letters of text in lowercase, so "D.S. al Coda" is "dsalcoda"
auto get_letters(const QString& text) -> QString {
  QString letters;
  for (const auto character : text) {
    if (character.isLetter()) {
      letters += character.toLower();
    }
  }
  return letters;
}

void read_words(MeasureMarks& marks, const QString& words) {
  static const QRegularExpression DA_CAPO("^(dc|dacapo)(al(fine|coda))?$");
  static const QRegularExpression DAL_SEGNO(
      "^(ds|dalsegno)(al(fine|coda))?$");
  const auto letters = get_letters(words);
  if (DA_CAPO.match(letters).hasMatch()) {
    marks.jump = Jump::da_capo;
  } else if (DAL_SEGNO.match(letters).hasMatch()) {
    marks.jump = Jump::dal_segno;
  } else if (letters == "tocoda") {
    marks.to_coda = true;
  } else if (letters == "coda") {
    marks.coda = true;
  } else if (letters == "fine") {
    marks.fine = true;
  }
}

auto has_attribute(const xmlNode& node, const char* const attribute_name)
    -> bool {
  return get_maybe_attribute(node, attribute_name).has_value();
}

void read_sound(MeasureMarks& marks, const xmlNode& sound) {
  if (get_maybe_attribute(sound, "dacapo") == "yes") {
    marks.jump = Jump::da_capo;
  }
  if (has_attribute(sound, "dalsegno")) {
    marks.jump = Jump::dal_segno;
  }
  marks.segno = marks.segno || has_attribute(sound, "segno");
  marks.coda = marks.coda || has_attribute(sound, "coda");
  marks.to_coda = marks.to_coda || has_attribute(sound, "tocoda");
  marks.fine = marks.fine || has_attribute(sound, "fine");
}

// a count bigger than an int is more than the max too
auto read_count(const QString& text) -> std::optional<int> {
  auto is_int = false;
  const auto count = text.trimmed().toInt(&is_int);
  if (is_int) {
    return count;
  }
  const auto is_digits = !text.trimmed().isEmpty() &&
                         std::ranges::all_of(text.trimmed(),
                                             [](const QChar character) -> bool {
                                               return character.isDigit();
                                             });
  if (is_digits) {
    return MAX_REPEAT_TIMES + 1;
  }
  return std::nullopt;
}

// false if the barline repeats too many times
auto read_barline(MeasureMarks& marks, xmlNode& barline) -> bool {
  for (auto& child : get_xml_children(barline)) {
    const auto name = get_xml_name(child);
    if (name == "repeat") {
      const auto direction = get_maybe_attribute(child, "direction");
      if (direction == "forward") {
        marks.forward_repeat = true;
      } else if (direction == "backward") {
        const auto maybe_times = get_maybe_attribute(child, "times");
        const auto times =
            maybe_times.has_value()
                ? read_count(QString::fromStdString(*maybe_times)).value_or(2)
                : 2;
        if (times > MAX_REPEAT_TIMES) {
          return false;
        }
        marks.backward_repeat_times = std::max(times, 1);
      }
    } else if (name == "ending") {
      const auto type = get_maybe_attribute(child, "type");
      if (type == "start") {
        const auto numbers =
            QString::fromStdString(
                get_maybe_attribute(child, "number").value_or(""))
                .split(QRegularExpression("[, ]"), Qt::SkipEmptyParts);
        for (const auto& number_text : numbers) {
          const auto maybe_number = read_count(number_text);
          if (!maybe_number.has_value() || *maybe_number < 1) {
            continue;
          }
          if (*maybe_number > MAX_REPEAT_TIMES) {
            return false;
          }
          marks.ending_numbers.push_back(*maybe_number);
        }
      } else if (type == "stop" || type == "discontinue") {
        marks.ending_stops = true;
      }
    } else if (name == "segno") {
      marks.segno = true;
    } else if (name == "coda") {
      marks.coda = true;
    }
  }
  return true;
}

void read_direction(MeasureMarks& marks, xmlNode& direction) {
  for (auto& child : get_xml_children(direction)) {
    const auto name = get_xml_name(child);
    if (name == "direction-type") {
      for (auto& symbol : get_xml_children(child)) {
        const auto symbol_name = get_xml_name(symbol);
        if (symbol_name == "segno") {
          marks.segno = true;
        } else if (symbol_name == "coda") {
          marks.coda = true;
        } else if (symbol_name == "words") {
          read_words(marks, get_qstring_content(symbol));
        }
      }
    } else if (name == "sound") {
      read_sound(marks, child);
    }
  }
}

void merge_marks(MeasureMarks& marks, const MeasureMarks& part_marks) {
  marks.forward_repeat = marks.forward_repeat || part_marks.forward_repeat;
  marks.backward_repeat_times =
      std::max(marks.backward_repeat_times, part_marks.backward_repeat_times);
  if (marks.ending_numbers.empty()) {
    marks.ending_numbers = part_marks.ending_numbers;
  }
  marks.ending_stops = marks.ending_stops || part_marks.ending_stops;
  marks.segno = marks.segno || part_marks.segno;
  marks.coda = marks.coda || part_marks.coda;
  marks.to_coda = marks.to_coda || part_marks.to_coda;
  marks.fine = marks.fine || part_marks.fine;
  if (marks.jump == Jump::none) {
    marks.jump = part_marks.jump;
  }
}

// scores often mark where to-coda goes with a coda too
void find_to_coda(QList<MeasureMarks>& measures) {
  const auto says_to_coda = std::ranges::any_of(
      measures,
      [](const MeasureMarks& marks) -> bool { return marks.to_coda; });
  if (says_to_coda) {
    return;
  }
  const auto first_coda = std::ranges::find_if(
      measures, [](const MeasureMarks& marks) -> bool { return marks.coda; });
  if (first_coda == measures.end() ||
      std::ranges::none_of(std::next(first_coda), measures.end(),
                           [](const MeasureMarks& marks) -> bool {
                             return marks.coda;
                           })) {
    return;
  }
  first_coda->coda = false;
  first_coda->to_coda = true;
}

struct Ending {
  // the index of the ending's last measure
  int last_index = 0;
  // the most passes of any ending in its set, which is how many times its
  // backward repeat plays
  int set_passes = 0;
  // the last ending of its set, which also plays after a jump
  bool is_last = false;
};

// the ending starting at each measure that starts one, or nullopt if one
// doesn't stop or two overlap
auto get_endings(const QList<MeasureMarks>& measures)
    -> std::optional<QList<std::optional<Ending>>> {
  const auto number_of_measures = static_cast<int>(measures.size());
  QList<std::optional<Ending>> endings(number_of_measures);
  // the indexes of the starts of the endings in the current set
  QList<int> set_starts;
  auto set_passes = 0;
  const auto finish_set = [&]() -> void {
    for (const auto start_index : set_starts) {
      endings[start_index]->set_passes = set_passes;
    }
    if (!set_starts.empty()) {
      endings[set_starts.back()]->is_last = true;
    }
    set_starts.clear();
    set_passes = 0;
  };
  auto index = 0;
  while (index < number_of_measures) {
    const auto& ending_numbers = measures.at(index).ending_numbers;
    if (ending_numbers.empty()) {
      finish_set();
      ++index;
      continue;
    }
    auto last_index = index;
    while (!measures.at(last_index).ending_stops) {
      ++last_index;
      if (last_index == number_of_measures ||
          !measures.at(last_index).ending_numbers.empty()) {
        return std::nullopt;
      }
    }
    Ending ending;
    ending.last_index = last_index;
    endings[index] = ending;
    set_starts.push_back(index);
    set_passes = std::max(set_passes, std::ranges::max(ending_numbers));
    index = last_index + 1;
  }
  finish_set();
  return endings;
}

// every forward repeat needs a backward repeat before the next one
auto forward_repeats_close(const QList<MeasureMarks>& measures) -> bool {
  auto open = false;
  for (const auto& measure : measures) {
    if (measure.forward_repeat) {
      if (open) {
        return false;
      }
      open = true;
    }
    if (measure.backward_repeat_times > 0) {
      open = false;
    }
  }
  return !open;
}

// the last segno at or before jump_index, or else the first anywhere
auto find_segno(const QList<MeasureMarks>& measures, const int jump_index)
    -> std::optional<int> {
  for (auto index = jump_index; index >= 0; --index) {
    if (measures.at(index).segno) {
      return index;
    }
  }
  const auto found = std::ranges::find_if(
      measures, [](const MeasureMarks& measure) -> bool {
        return measure.segno;
      });
  if (found == measures.cend()) {
    return std::nullopt;
  }
  return static_cast<int>(std::distance(measures.cbegin(), found));
}

auto find_coda(const QList<MeasureMarks>& measures, const int after_index)
    -> std::optional<int> {
  for (auto index = after_index + 1; index < measures.size(); ++index) {
    if (measures.at(index).coda) {
      return index;
    }
  }
  return std::nullopt;
}

}  // namespace

auto read_measure_marks(xmlNode& score) -> ReadMeasureMarks {
  ReadMeasureMarks result;
  auto& measures = result.measures;
  for (auto& part : get_xml_children(score)) {
    if (get_xml_name(part) != "part") {
      continue;
    }
    auto index = 0;
    for (auto& measure : get_xml_children(part)) {
      if (get_xml_name(measure) != "measure") {
        continue;
      }
      MeasureMarks part_marks;
      for (auto& child : get_xml_children(measure)) {
        const auto name = get_xml_name(child);
        if (name == "barline") {
          if (!read_barline(part_marks, child)) {
            result.error =
                ReadMeasureMarks::tr(
                    "The repeat in measure %1 plays more than %2 times")
                    .arg(QString::fromStdString(
                             get_maybe_attribute(measure, "number")
                                 .value_or(std::to_string(index + 1))))
                    .arg(MAX_REPEAT_TIMES);
            return result;
          }
        } else if (name == "direction") {
          read_direction(part_marks, child);
        } else if (name == "sound") {
          read_sound(part_marks, child);
        }
      }
      if (index == measures.size()) {
        measures.push_back(part_marks);
      } else {
        merge_marks(measures[index], part_marks);
      }
      ++index;
    }
  }
  find_to_coda(measures);
  return result;
}

auto get_measure_order(const QList<MeasureMarks>& measures)
    -> std::optional<QList<int>> {
  const auto maybe_endings = get_endings(measures);
  if (!maybe_endings.has_value() || !forward_repeats_close(measures)) {
    return std::nullopt;
  }
  const auto& endings = *maybe_endings;
  const auto number_of_measures = static_cast<int>(measures.size());

  QList<int> order;
  QList<bool> jumps_taken(number_of_measures, false);
  // where a backward repeat goes back to
  auto section_start = 0;
  // which time through the current section
  auto pass = 1;
  auto after_jump = false;
  // the ending being played, if any
  std::optional<Ending> current_ending;
  auto index = 0;
  while (index < number_of_measures) {
    const auto& measure = measures.at(index);
    const auto& maybe_ending = endings.at(index);
    if (maybe_ending.has_value()) {
      const auto plays = after_jump
                             ? maybe_ending->is_last
                             : measure.ending_numbers.contains(pass);
      if (!plays) {
        index = maybe_ending->last_index + 1;
        continue;
      }
      current_ending = maybe_ending;
    }
    // coming back to a forward repeat from its backward repeat doesn't start
    // a new section
    if (measure.forward_repeat && !after_jump && index != section_start) {
      section_start = index;
      pass = 1;
    }

    order.push_back(index);

    if (after_jump && measure.fine) {
      break;
    }
    if (after_jump && measure.to_coda) {
      const auto maybe_coda = find_coda(measures, index);
      if (!maybe_coda.has_value()) {
        return std::nullopt;
      }
      index = *maybe_coda;
      current_ending.reset();
      continue;
    }

    // a backward repeat in an ending plays as many passes as its set has
    const auto times =
        current_ending.has_value()
            ? std::max(measure.backward_repeat_times, current_ending->set_passes)
            : measure.backward_repeat_times;
    if (measure.backward_repeat_times > 0 && !after_jump && pass < times) {
      ++pass;
      index = section_start;
      current_ending.reset();
      continue;
    }
    const auto ending_ends =
        current_ending.has_value() && current_ending->last_index == index;
    // a finished repeat, or the last ending of a set, starts a new section
    if (measure.backward_repeat_times > 0 ||
        (ending_ends && current_ending->is_last)) {
      section_start = index + 1;
      pass = 1;
    }
    if (ending_ends) {
      current_ending.reset();
    }

    if (measure.jump != Jump::none && !jumps_taken.at(index)) {
      jumps_taken[index] = true;
      after_jump = true;
      current_ending.reset();
      if (measure.jump == Jump::da_capo) {
        index = 0;
      } else {
        const auto maybe_segno = find_segno(measures, index);
        if (!maybe_segno.has_value()) {
          return std::nullopt;
        }
        index = *maybe_segno;
      }
      continue;
    }
    ++index;
  }
  return order;
}
