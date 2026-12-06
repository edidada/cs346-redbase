#include "ex_hash_join.h"
EXHashJoin::EXHashJoin(Iterator *lhs, Iterator *rhs, RC &status, int count, const Condition *conditions)
    : NestedLoopJoin(lhs, rhs, status, count, conditions) {
  if (status != 0) return;
  bSorted = false;
  for (int i = 0; i < count; ++i) {
    if (oFilters[i].op == EQ_OP && lKeys[i].attrType == INT && rKeys[i].attrType == INT) {
      EXkey_ = i;
      break;
    }
  }
  if (EXkey_ < 0) status = QL_BADJOINKEY;
}
int EXHashJoin::EXKey(const Tuple &tuple, bool left_side) const {
  const char *bytes;
  tuple.GetData(bytes);
  int offset = left_side ? lKeys[EXkey_].offset : rKeys[EXkey_].offset;
  return read_unaligned<int>(bytes + offset);
}
RC EXHashJoin::EXLoadBlock() {
  EXlookup_.clear();
  EXmatch_ = EXlookup_.end();
  EXend_ = EXlookup_.end();
  EXrows_.clear();
  if (EXleft_open_) {
    RC rc = lhsIt->Close();
    EXleft_open_ = false;
    if (rc) return rc;
  }
  while (!EXright_eof_ && EXrows_.size() < EX_BLOCK_ROWS) {
    RC rc = rhsIt->GetNext(right);
    if (rc == rhsIt->Eof()) { EXright_eof_ = true; break; }
    if (rc) return rc;
    EXrows_.push_back(right);
  }
  if (EXrows_.empty()) return QL_EOF;
  for (size_t i = 0; i < EXrows_.size(); ++i) EXlookup_.emplace(EXKey(EXrows_[i], false), i);
  RC rc = lhsIt->Open();
  if (rc) return rc;
  EXleft_open_ = true;
  EXmatch_ = EXlookup_.end();
  EXend_ = EXlookup_.end();
  return 0;
}
RC EXHashJoin::Open() {
  if (bIterOpen) return QL_ALREADYOPEN;
  RC rc = IsValid();
  if (rc) return rc;
  if (EXkey_ < 0) return QL_BADJOINKEY;
  rc = rhsIt->Open();
  if (rc) return rc;
  bIterOpen = true;
  EXright_eof_ = false;
  rc = EXLoadBlock();
  if (rc == QL_EOF) return 0;
  if (rc) { Close(); return rc; }
  return 0;
}
RC EXHashJoin::GetNext(Tuple &tuple) {
  if (!bIterOpen) return QL_FNOTOPEN;
  while (true) {
    while (EXmatch_ != EXend_) {
      auto index = EXmatch_++->second;
      bool joined = false;
      EvalJoin(tuple, joined, &left, &EXrows_[index]);
      if (joined) return 0;
    }
    if (!EXleft_open_) return QL_EOF;
    RC rc = lhsIt->GetNext(left);
    if (rc == lhsIt->Eof()) {
      rc = EXLoadBlock();
      if (rc) return rc;
      continue;
    }
    if (rc) return rc;
    auto range = EXlookup_.equal_range(EXKey(left, true));
    EXmatch_ = range.first;
    EXend_ = range.second;
  }
}
RC EXHashJoin::Close() {
  if (!bIterOpen) return QL_FNOTOPEN;
  RC left_rc = EXleft_open_ ? lhsIt->Close() : 0;
  RC right_rc = rhsIt->Close();
  EXleft_open_ = false;
  bIterOpen = false;
  EXlookup_.clear();
  EXmatch_ = EXlookup_.end();
  EXend_ = EXlookup_.end();
  EXrows_.clear();
  return left_rc ? left_rc : right_rc;
}
std::string EXHashJoin::Explain() { return "EXHashJoin[128 right rows]\n" + lhsIt->Explain() + rhsIt->Explain(); }
