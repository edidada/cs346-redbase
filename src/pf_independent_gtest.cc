#include <algorithm>
#include <climits>
#include <cstring>
#include <map>
#include <random>
#include <utility>
#include <vector>
#include "pf.h"
#include "pf_hashtable.h"
#include "gtest/gtest.h"

TEST(PFIndependent, AnonymousBlocksPreserveLivePayloadAcrossReuse) {
  PF_Manager manager;
  std::vector<std::pair<char *, int>> live;
  std::mt19937 random(346);
  int size = 0;
  ASSERT_EQ(manager.GetBlockSize(size), 0);
  ASSERT_GE(size, static_cast<int>(sizeof(int)));
  for (int step = 0; step < 10000; ++step) {
    if (live.empty() || (live.size() < 30 && random() % 2 == 0)) {
      char *block = nullptr;
      ASSERT_EQ(manager.AllocateBlock(block), 0);
      ASSERT_NE(block, nullptr);
      int value = static_cast<int>(random());
      std::memcpy(block, &value, sizeof(value));
      live.push_back({block, value});
    } else {
      size_t index = random() % live.size();
      ASSERT_EQ(manager.DisposeBlock(live[index].first), 0);
      live[index] = live.back();
      live.pop_back();
    }
    for (const auto &entry : live) {
      int actual;
      std::memcpy(&actual, entry.first, sizeof(actual));
      ASSERT_EQ(actual, entry.second);
    }
  }
  for (const auto &entry : live) ASSERT_EQ(manager.DisposeBlock(entry.first), 0);
}
TEST(PFIndependent, SignedExtremeHashKeysMatchMap) {
  PF_HashTable table(20);
  std::map<std::pair<int, int>, int> expected;
  const std::vector<int> keys{INT_MIN, -100, -1, 0, 1, 100, INT_MAX};
  int slot = 0;
  for (int fd : keys) {
    for (int page : keys) {
      ASSERT_EQ(table.Insert(fd, page, slot), 0);
      expected[{fd, page}] = slot++;
    }
  }
  for (const auto &entry : expected) {
    int actual = -1;
    ASSERT_EQ(table.Find(entry.first.first, entry.first.second, actual), 0);
    EXPECT_EQ(actual, entry.second);
  }
  for (const auto &entry : expected) ASSERT_EQ(table.Delete(entry.first.first, entry.first.second), 0);
}
