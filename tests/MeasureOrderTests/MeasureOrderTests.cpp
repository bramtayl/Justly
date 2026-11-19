#include "MeasureOrderTests.hpp"
#include "io/measure_order.hpp"

Q_DECLARE_METATYPE(QList<MeasureMarks>)

namespace {

auto plain() -> MeasureMarks { return {}; }

auto forward_repeat() -> MeasureMarks {
  MeasureMarks marks;
  marks.forward_repeat = true;
  return marks;
}

auto backward_repeat(const int times = 2) -> MeasureMarks {
  MeasureMarks marks;
  marks.backward_repeat_times = times;
  return marks;
}

// a one-measure ending
auto ending(const QList<int>& numbers, const bool repeats) -> MeasureMarks {
  MeasureMarks marks;
  marks.ending_numbers = numbers;
  marks.ending_stops = true;
  if (repeats) {
    marks.backward_repeat_times = 2;
  }
  return marks;
}

auto jump(const Jump kind) -> MeasureMarks {
  MeasureMarks marks;
  marks.jump = kind;
  return marks;
}

auto segno() -> MeasureMarks {
  MeasureMarks marks;
  marks.segno = true;
  return marks;
}

auto coda() -> MeasureMarks {
  MeasureMarks marks;
  marks.coda = true;
  return marks;
}

auto to_coda() -> MeasureMarks {
  MeasureMarks marks;
  marks.to_coda = true;
  return marks;
}

auto fine() -> MeasureMarks {
  MeasureMarks marks;
  marks.fine = true;
  return marks;
}

}  // namespace

// an empty expected order means the measures can't be followed
void MeasureOrderTests::test_measure_order_data() {
  QTest::addColumn<QList<MeasureMarks>>("measures");
  QTest::addColumn<QList<int>>("expected_order");

  QTest::newRow("plain") << QList({plain(), plain(), plain()})
                         << QList({0, 1, 2});
  QTest::newRow("repeat") << QList({plain(), forward_repeat(),
                                    backward_repeat(), plain()})
                          << QList({0, 1, 2, 1, 2, 3});
  QTest::newRow("repeat from the start")
      << QList({plain(), backward_repeat(), plain()})
      << QList({0, 1, 0, 1, 2});
  QTest::newRow("repeat times") << QList({backward_repeat(3)})
                                << QList({0, 0, 0});
  QTest::newRow("repeats in a row")
      << QList({backward_repeat(), backward_repeat()})
      << QList({0, 0, 1, 1});
  QTest::newRow("endings") << QList({forward_repeat(), ending({1}, true),
                                     ending({2}, false)})
                           << QList({0, 1, 0, 2});
  QTest::newRow("ending for two passes")
      << QList({forward_repeat(), ending({1, 2}, true), ending({3}, false)})
      << QList({0, 1, 0, 1, 0, 2});
  QTest::newRow("da capo") << QList({plain(), jump(Jump::da_capo)})
                           << QList({0, 1, 0, 1});
  QTest::newRow("da capo al fine")
      << QList({fine(), plain(), jump(Jump::da_capo)}) << QList({0, 1, 2, 0});
  QTest::newRow("dal segno")
      << QList({plain(), segno(), jump(Jump::dal_segno)})
      << QList({0, 1, 2, 1, 2});
  QTest::newRow("dal segno al coda")
      << QList({segno(), to_coda(), jump(Jump::dal_segno), coda()})
      << QList({0, 1, 2, 0, 1, 3});
  QTest::newRow("repeats after a da capo")
      << QList({forward_repeat(), backward_repeat(), jump(Jump::da_capo)})
      << QList({0, 1, 0, 1, 2, 0, 1, 2});
  QTest::newRow("last ending after a da capo")
      << QList({forward_repeat(), ending({1}, true), ending({2}, false),
                jump(Jump::da_capo)})
      << QList({0, 1, 0, 2, 3, 0, 2, 3});

  QTest::newRow("forward repeat at the end")
      << QList({forward_repeat()}) << QList<int>();
  QTest::newRow("forward repeat before another")
      << QList({forward_repeat(), forward_repeat(), backward_repeat()})
      << QList<int>();
  QTest::newRow("dal segno without a segno")
      << QList({jump(Jump::dal_segno)}) << QList<int>();
  auto unstopped_ending = ending({1}, false);
  unstopped_ending.ending_stops = false;
  QTest::newRow("ending without a stop")
      << QList({unstopped_ending, plain()}) << QList<int>();
  QTest::newRow("to coda without a coda")
      << QList({to_coda(), jump(Jump::da_capo)}) << QList<int>();
}

void MeasureOrderTests::test_measure_order() {
  QFETCH(const QList<MeasureMarks>, measures);
  QFETCH(const QList<int>, expected_order);

  QCOMPARE(get_measure_order(measures).value_or(QList<int>()), expected_order);
}

QTEST_MAIN(MeasureOrderTests)
