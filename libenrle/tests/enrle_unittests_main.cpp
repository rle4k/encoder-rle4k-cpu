// Self-owned gtest entry point (gtest_main.lib is NOT linked).
// Why: some windows-msvc hosts carry a static gtest.lib without the
// gtest_main.lib companion; depending on gtest.lib alone keeps the test
// target buildable on every host.
#include <gtest/gtest.h>

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
