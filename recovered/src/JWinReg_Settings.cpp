#include "recovered_settings.hpp"
#include <vector>
// The API's zero result is success; stored values are single-byte REG_BINARY.
// Original 0x004257a0 / 0x004257d0 / 0x00425820 / 0x004258c0.
JWinReg::JWinReg():currentKey(nullptr){}
JWinReg::~JWinReg(){Close();}
int JWinReg::Create(HKEY root,const JString& name){return RegCreateKeyA(root,name.c_str(),&currentKey)==0;}
int JWinReg::Close(){
    if(!currentKey)return 0;
    LONG result=RegCloseKey(currentKey);currentKey=nullptr;return result==0;
}
// Original 0x00425a90. REG_BINARY writes report one for a successful API result.
int JWinReg::SetBinary(const JString& name,const unsigned char* data,unsigned long size){
    if(!currentKey)return 0;
    return RegSetValueExA(currentKey,name.c_str(),0,3,data,size)==0;
}
// Original 0x00425bb0 / 0x00425c10. Two query passes, including type/size checks.
int JWinReg::SetByte(const JString& name,const BYTE& data){
    if(!currentKey)return 0;
    return RegSetValueExA(currentKey,name.c_str(),0,3,&data,1)==0;
}
int JWinReg::GetByte(const JString& name,BYTE& data){
    if(!currentKey)return 0;
    DWORD size=0,type=0;
    if(RegQueryValueExA(currentKey,name.c_str(),nullptr,&type,nullptr,&size)!=0)return 0;
    if(type!=3||size!=1)return 0;
    return RegQueryValueExA(currentKey,name.c_str(),nullptr,&type,&data,&size)==0;
}

// Original 0x00425870. Registry accessors return one on success.
int JWinReg::Open(HKEY root,const JString& name) {
    return RegOpenKeyA(root,name.c_str(),&currentKey)==ERROR_SUCCESS;
}

// Original 0x00425910. REG_SZ includes its terminating NUL in the byte count.
int JWinReg::SetString(const JString& name,const JString& value) {
    if(!currentKey)return 0;
    const DWORD byteCount=value.Length()+1;
    return RegSetValueExA(currentKey,name.c_str(),0,REG_SZ,
        reinterpret_cast<const BYTE*>(value.c_str()),byteCount)==ERROR_SUCCESS;
}

// Original 0x00425980. The PDB disassembly performs a size/type query, then
// reads the value and assigns the resulting NUL-terminated text to `value`.
int JWinReg::GetString(const JString& name,JString& value) {
    if(!currentKey)return 0;
    DWORD type=0,byteCount=0;
    if(RegQueryValueExA(currentKey,name.c_str(),nullptr,&type,nullptr,&byteCount)!=ERROR_SUCCESS)
        return 0;
    if(type!=REG_SZ)return 0;

    std::vector<char> text(static_cast<size_t>(byteCount)+1,0);
    DWORD readType=type;
    DWORD readCount=byteCount;
    if(RegQueryValueExA(currentKey,name.c_str(),nullptr,&readType,
            reinterpret_cast<BYTE*>(text.data()),&readCount)!=ERROR_SUCCESS ||
       readType!=REG_SZ)
        return 0;
    text[readCount]=0;
    JString recoveredValue(text.data());
    value=recoveredValue;
    return 1;
}

// Original 0x00425af0. Type and exact byte count are checked before reading.
int JWinReg::GetBinary(const JString& name,unsigned char* data,unsigned long expectedSize) {
    if(!currentKey)return 0;
    DWORD type=0,byteCount=0;
    if(RegQueryValueExA(currentKey,name.c_str(),nullptr,&type,nullptr,&byteCount)!=ERROR_SUCCESS)
        return 0;
    if(type!=REG_BINARY || byteCount!=expectedSize)return 0;
    return RegQueryValueExA(currentKey,name.c_str(),nullptr,&type,
        reinterpret_cast<BYTE*>(data),&byteCount)==ERROR_SUCCESS;
}

// Original 0x00425cc0.
int JWinReg::SetDWord(const JString& name,const DWORD& data) {
    if(!currentKey)return 0;
    return RegSetValueExA(currentKey,name.c_str(),0,REG_DWORD,
        reinterpret_cast<const BYTE*>(&data),sizeof(DWORD))==ERROR_SUCCESS;
}

// Original 0x00425d20. The value is accepted only as a four-byte REG_DWORD.
int JWinReg::GetDWord(const JString& name,DWORD& data) {
    if(!currentKey)return 0;
    DWORD type=0,byteCount=0;
    if(RegQueryValueExA(currentKey,name.c_str(),nullptr,&type,nullptr,&byteCount)!=ERROR_SUCCESS)
        return 0;
    if(type!=REG_DWORD || byteCount!=sizeof(DWORD))return 0;
    return RegQueryValueExA(currentKey,name.c_str(),nullptr,&type,
        reinterpret_cast<BYTE*>(&data),&byteCount)==ERROR_SUCCESS;
}

// Original 0x00425dc0.
int JWinReg::DeleteValue(const JString& name) {
    if(!currentKey)return 0;
    return RegDeleteValueA(currentKey,name.c_str())==ERROR_SUCCESS;
}
