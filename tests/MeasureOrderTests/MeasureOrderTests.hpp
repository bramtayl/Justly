#pragma once

#include "TestFixture.hpp"

struct MeasureOrderTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_measure_order_data();
  static void test_measure_order();
};
