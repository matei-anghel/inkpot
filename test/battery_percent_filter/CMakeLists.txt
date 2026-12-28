add_executable(BatteryPercentFilterTest BatteryPercentFilterTest.cpp)

target_include_directories(BatteryPercentFilterTest PRIVATE
  ${REPO_ROOT}/lib/hal
)

target_link_libraries(BatteryPercentFilterTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BatteryPercentFilterTest)
