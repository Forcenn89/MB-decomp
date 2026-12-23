#include "recovered_map.hpp"

// Original JBaseList functions are in disassembly/JList.asm. The PDB records a
// 12-byte x86 object: vptr, count at +4, firstItem at +8.
JBaseList::JBaseList() : count(0), firstItem(nullptr) {} // 0x0041bcb0

JBaseList::~JBaseList() { Empty(); } // 0x0041bce0

void* JBaseList::GetData(DWORD index) const { // 0x0041bd30
    return GetItemAt(index)->data;
}

DWORD JBaseList::Count() const { return count; } // 0x0041bd60

BYTE JBaseList::IsEmpty() const { return count == 0 ? 1 : 0; } // 0x0041bd80

void JBaseList::Append(void* data) { // 0x0041bdb0
    ListItem* newItem = new ListItem;
    newItem->data = data;
    newItem->next = nullptr;
    if (count == 0) {
        firstItem = newItem;
    } else {
        GetLastItem()->next = newItem;
    }
    ++count;
}

void JBaseList::InsertBefore(DWORD index, void* data) { // 0x0041be20
    ListItem* newItem = new ListItem;
    newItem->data = data;
    newItem->next = GetItemAt(index);
    if (index == 0) {
        firstItem = newItem;
    } else {
        GetItemAt(index - 1)->next = newItem;
    }
    ++count;
}

void JBaseList::Remove(DWORD index) { // 0x0041bea0
    ListItem* item = GetItemAt(index);
    ListItem* nextItem = item->next;
    if (index == 0) {
        firstItem = nextItem;
    } else {
        GetItemAt(index - 1)->next = nextItem;
    }
    delete item;
    --count;
}

void JBaseList::Empty() { // 0x0041bf20
    ListItem* item = firstItem;
    while (item) {
        ListItem* nextItem = item->next;
        delete item;
        item = nextItem;
    }
    firstItem = nullptr;
    count = 0;
}

ListItem* JBaseList::GetFirstItem() const { return firstItem; } // 0x0041bf80

ListItem* JBaseList::GetLastItem() const { // 0x0041bfa0
    if (count == 0) return nullptr;
    ListItem* item = firstItem;
    while (item->next) item = item->next;
    return item;
}

ListItem* JBaseList::GetItemAt(DWORD index) const { // 0x0041bfe0
    DWORD currentIndex = 0;
    ListItem* item = firstItem;
    while (currentIndex != index) {
        item = item->next;
        ++currentIndex;
    }
    return item;
}
