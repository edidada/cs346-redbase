#ifndef EX_HASH_JOIN_H
#define EX_HASH_JOIN_H
#include <unordered_map>
#include <vector>
#include "nested_loop_join.h"

// Bounded block hash join. Owns children as NestedLoopJoin does; borrows predicate strings.
class EXHashJoin : public NestedLoopJoin {
 public:
  EXHashJoin(Iterator *lhs, Iterator *rhs, RC &status, int count, const Condition *conditions);
  RC Open() override;
  RC Close() override;
  RC GetNext(Tuple &tuple) override;
  std::string Explain() override;
 private:
  RC EXLoadBlock();
  int EXKey(const Tuple &tuple, bool left_side) const;
  static constexpr size_t EX_BLOCK_ROWS = 128;
  int EXkey_ = -1;
  bool EXleft_open_ = false;
  bool EXright_eof_ = false;
  std::vector<Tuple> EXrows_;
  std::unordered_multimap<int, size_t> EXlookup_;
  std::unordered_multimap<int, size_t>::iterator EXmatch_;
  std::unordered_multimap<int, size_t>::iterator EXend_;
};
#endif
