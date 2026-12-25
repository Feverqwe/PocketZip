// TextPairs.h

#ifndef ZIP7_INC_FM_TEXT_PAIRS_H
#define ZIP7_INC_FM_TEXT_PAIRS_H

#include "Common/MyString.h"
#include "common/collections/MyVector.h"

struct CTextPair {
    UString ID;
    UString Value;
};

class CPairsStorage {
    CObjectVector<CTextPair> Pairs;

    int FindID(const UString &id) const;

  public:
    void Clear() { Pairs.Clear(); }
    void ReadFromString(const UString &text);

    bool GetValue(const UString &id, UString &value) const;
};

#endif
