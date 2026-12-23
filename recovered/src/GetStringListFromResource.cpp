#include "recovered_map.hpp"
// Original 0x00424a90, 486 bytes. This routine assumes an '_' sentinel in the
// resource; all 40 supplied map resources have one. No malformed-input policy
// is invented here. The original temporary allocation is also retained.
int GetStringListFromResource(JStringList& list,int resId) {
    HRSRC info=FindResourceA(nullptr,MAKEINTRESOURCEA(static_cast<WORD>(resId)),MAKEINTRESOURCEA(10));
    if(!info) return 0;
    HGLOBAL resource=LoadResource(nullptr,info);
    if(!resource) return 0;
    const char* data=static_cast<const char*>(LockResource(resource));
    if(!data) return 0;
    unsigned int size=0;
    while(data[size]!='_') ++size;
    char* buffer=new char[size+1];
    for(unsigned int i=0;i<size;++i) buffer[i]=data[i];
    buffer[size]=0;
    list.Empty();
    JString text(buffer);
    unsigned int start=0;
    while(start<text.Length()) {
        int end=text.FindChar('\n',start);
        if(end>=0) {
            JString line=text.ExtractString(start,static_cast<unsigned int>(end));
            line.ReplaceChar('\r','\n');
            line.Strip(JString::TRAILING,'\n');
            list.Append(line);
            start=static_cast<unsigned int>(end)+1;
        } else {
            JString line=text.ExtractString(start,text.Length()-1);
            list.Append(line);
            break;
        }
    }
    return 1;
}
