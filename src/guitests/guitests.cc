#include <QTest>
#include <iostream>

#include "TestAddPreset.h"
#include "TestComparePresets.h"
#include "TestMainWindow.h"
#include "TestModuleCache.h"
#include "TestPresetName.h"
#include "TestReloadPresets.h"
#include "TestTabManager.h"
#include "TestValueRounding.h"

template <typename TestClass>
int runTests(MainWindow *window)
{
  TestClass tc;
  tc.setWindow(window);
  return QTest::qExec(&tc);
  return 0;
}

int runAllTest(MainWindow *window)
{
  int totalTestFailures = 0;
  std::cout << "******************************* RUN UX TESTS ********************************"
            << std::endl;
  totalTestFailures += runTests<TestTabManager>(window);
  totalTestFailures += runTests<TestAddPreset>(window);
  totalTestFailures += runTests<TestMainWindow>(window);
  totalTestFailures += runTests<TestComparePresets>(window);
  totalTestFailures += runTests<TestPresetName>(window);
  totalTestFailures += runTests<TestValueRounding>(window);
  totalTestFailures += runTests<TestModuleCache>(window);
  totalTestFailures += runTests<TestReloadPresets>(window);
  std::cout << "********************************** RESULTS *********************************"
            << std::endl;
  std::cout << "Failures: " << totalTestFailures << std::endl;
  return totalTestFailures;
}
