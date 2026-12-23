#include "recovered_map.hpp"

JStringList::JStringList() = default; // 0x00424820

JStringList::~JStringList() { Empty(); } // 0x00424850

DWORD JStringList::Count() const { return list.Count(); } // 0x004248b0

BYTE JStringList::IsEmpty() const { return list.IsEmpty(); } // 0x004248d0

void JStringList::Append(const JString& value) { // 0x004248f0
    JString* newString = new JString(value);
    list.Append(newString);
}

void JStringList::Remove(DWORD index) { // 0x00424980
    JString* value = static_cast<JString*>(list.GetData(index));
    if (value) delete value;
    list.Remove(index);
}

void JStringList::Empty() { // 0x004249e0
    for (DWORD index = 0; index < list.Count(); ++index) {
        JString* value = static_cast<JString*>(list.GetData(index));
        if (value) delete value;
    }
    list.Empty();
}

const JString& JStringList::GetString(DWORD index) const { // 0x00424a60
    return *static_cast<const JString*>(list.GetData(index));
}
