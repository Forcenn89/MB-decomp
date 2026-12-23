#include "recovered_map.hpp"
#include <vector>
// Runtime calls are retained as boundaries, including locale-sensitive case
// conversion. On Windows these are the real CRT functions, not ASCII substitutes.
#ifdef MAGEBROS_ANALYSIS_TEST
extern "C" decltype(sizeof(0)) strlen(const char*);
extern "C" char* strcpy(char*,const char*);
extern "C" char* strncpy(char*,const char*,decltype(sizeof(0)));
extern "C" int strcmp(const char*,const char*);
char* recovered_crt_ltoa(int,char*,int);
char* recovered_crt_upper(char*);
char* recovered_crt_lower(char*);
#else
#include <stdlib.h>
#include <string.h>
#define recovered_crt_ltoa _ltoa
#define recovered_crt_upper _strupr
#define recovered_crt_lower _strlwr
#endif
namespace recovered_string_detail {
char number_buffer[40]; // original static buffer VA 0x004d6d68
char module_buffer[1001]; // PDB char[1001], VA 0x004d6d90; API limit is 1000
}
// Original 0x004235f0 / 0x00423640 / 0x004236b0 / 0x00423740 / 0x004237c0.
JString::JString():buffer(new char[1]){buffer[0]=0;}
JString::JString(char c):buffer(new char[2]){buffer[0]=c;buffer[1]=0;}
JString::JString(const char* s):buffer(nullptr){
    if(s){buffer=new char[strlen(s)+1];strcpy(buffer,s);}
    else{buffer=new char[1];buffer[0]=0;}
}
JString::JString(int number):buffer(nullptr){
    recovered_crt_ltoa(number,recovered_string_detail::number_buffer,10);
    buffer=new char[strlen(recovered_string_detail::number_buffer)+1];
    strcpy(buffer,recovered_string_detail::number_buffer);
}
JString::JString(const JString& other):buffer(nullptr){*this=other;}
// Original 0x004237f0. Self-assignment empties and nulls this object's buffer.
const JString& JString::operator=(const JString& other){
    if(buffer)delete[] buffer;
    buffer=nullptr;
    if(other.buffer){buffer=new char[strlen(other.buffer)+1];strcpy(buffer,other.buffer);}
    return *this;
}
// Original 0x00423870 / 0x00423910. Allocate before deleting, so self-append works.
const JString& JString::operator+=(char c){
    unsigned int length=static_cast<unsigned int>(strlen(buffer))+1u;
    char* out=new char[length+1u];
    strncpy(out,buffer,strlen(buffer));out[length-1]=c;out[length]=0;
    if(buffer)delete[] buffer;buffer=out;return *this;
}
const JString& JString::operator+=(const JString& other){
    unsigned int length=static_cast<unsigned int>(strlen(buffer)+strlen(other.buffer));
    char* out=new char[length+1u];
    strncpy(out,buffer,strlen(buffer));strncpy(out+strlen(buffer),other.buffer,strlen(other.buffer));out[length]=0;
    if(buffer)delete[] buffer;buffer=out;return *this;
}
// Original 0x004239f0 / 0x00423a30 / 0x00423a50.
JString::~JString(){if(buffer)delete[] buffer;buffer=nullptr;}
const char* JString::c_str()const{return buffer;}
unsigned int JString::Length()const{return static_cast<unsigned int>(strlen(buffer));}
// Original 0x00423a70. A NUL search succeeds at the terminator only when the
// starting position is strictly less than Length().
int JString::FindChar(char c,unsigned int start)const{
    unsigned int length=static_cast<unsigned int>(strlen(buffer));
    if(start>=length)return -1;
    for(unsigned int i=start;;++i){if(buffer[i]==c)return static_cast<int>(i);if(!buffer[i])return -1;}
}
// Original 0x00423ad0 / 0x00423b10. End position is inclusive.
int JString::IsEqualTo(const JString& other)const{return strcmp(buffer,other.buffer)==0;}
JString JString::ExtractString(unsigned int start,unsigned int end)const{
    JString out;unsigned int length=static_cast<unsigned int>(strlen(buffer));
    for(unsigned int i=start;i<length&&i<=end;++i)out+=buffer[i];
    return out;
}
// Original 0x00423bd0. Restarting the search is significant when replacing
// with NUL. The original loops forever for a present character replaced by itself.
void JString::ReplaceChar(char from,char to){
    for(;;){
        unsigned int i=0;
        while(buffer[i]!=from&&buffer[i])++i;
        if(buffer[i]!=from)return;
        buffer[i]=to;
    }
}
// Original 0x00423c20 / 0x00423c40.
void JString::ToUpper(){recovered_crt_upper(buffer);}
void JString::ToLower(){recovered_crt_lower(buffer);}
// Original 0x00423c60. Only enum values 0/1/2 trigger stripping.
void JString::Strip(StripType type,char c){
    unsigned int length=static_cast<unsigned int>(strlen(buffer));
    if(length&&(type==LEADING||type==BOTH)){
        unsigned int i=0;while(i<length&&buffer[i]==c)++i;
        if(i>0&&i<length)*this=ExtractString(i,length-1u);
        else if(i>=length)*this=JString("");
    }
    length=static_cast<unsigned int>(strlen(buffer));
    if(length&&(type==TRAILING||type==BOTH)){
        int i=static_cast<int>(length-1u);while(i>=0&&buffer[i]==c)--i;
        if(i>=0&&i<static_cast<int>(length-1u))*this=ExtractString(0,static_cast<unsigned int>(i));
        else if(i<0)*this=JString("");
    }
}
// Original 0x00423e50.
JString operator+(const JString& a,const JString& b){JString out(a);out+=b;return out;}
// Original 0x00424420. Only backslashes at index >0 are recognized.
JString GetJustPath(const JString& name){
    int i=static_cast<int>(name.Length()-1u);
    while(i>0){if(name.c_str()[i]=='\\')break;--i;}
    if(i>0)return name.ExtractString(0,static_cast<unsigned int>(i));
    return JString("\\");
}
// Original 0x00424500. This is the EXE directory, not the process working directory.
JString GetCurrentPath(){
    if(GetModuleFileNameA(nullptr,recovered_string_detail::module_buffer,1000))
        return GetJustPath(JString(recovered_string_detail::module_buffer));
    return JString("\\");
}
// Original 0x004245d0. The prefix is added even to an already absolute filename.
JString ConvertToFullPath(const JString& name,int quotes){
    JString directory=GetCurrentPath();JString out;
    if(quotes)out=JString('"')+directory+name+JString('"');
    else out=directory+name;
    return out;
}

// Original 0x00423ee0 / 0x00423fa0. Hex output is uppercase and an invalid
// input nibble is represented by '?', matching the original lookup routine.
JString ByteToHex(unsigned char value) {
    static constexpr char digits[] = "0123456789ABCDEF";
    JString result;
    result += digits[(value >> 4) & 0x0f];
    result += digits[value & 0x0f];
    return result;
}

unsigned char HexToByte(const JString& text) {
    static const JString digits("0123456789ABCDEF");
    const int high = digits.FindChar(text.c_str()[0], 0);
    const int low = digits.FindChar(text.c_str()[1], 0);
    if (high < 0 || low < 0) return static_cast<unsigned char>('?');
    return static_cast<unsigned char>((high << 4) | low);
}

void _ByteXOR(const unsigned char* input, unsigned char* output,
              unsigned int bufferSize, const JString& key) {
    const unsigned int keyLength = key.Length();
    for (unsigned int i = 0; i < bufferSize; ++i) {
        output[i] = static_cast<unsigned char>(
            input[i] ^ static_cast<unsigned char>(key.c_str()[i % keyLength]));
    }
}

JString EncryptString(const JString& input, const JString& key) {
    const unsigned int length = input.Length();
    std::vector<unsigned char> source(length);
    std::vector<unsigned char> encrypted(length);
    for (unsigned int i = 0; i < length; ++i)
        source[i] = static_cast<unsigned char>(input.c_str()[i]);
    _ByteXOR(source.data(), encrypted.data(), length, key);

    JString result;
    for (unsigned char value : encrypted) result += ByteToHex(value);
    return result;
}

JString DecryptString(const JString& input, const JString& key) {
    const unsigned int byteCount = input.Length() / 2;
    std::vector<unsigned char> encoded(byteCount);
    for (unsigned int i = 0; i < byteCount; ++i) {
        JString pair;
        pair += input.c_str()[i * 2];
        if (i * 2 + 1 < input.Length()) pair += input.c_str()[i * 2 + 1];
        else pair += '0';
        encoded[i] = HexToByte(pair);
    }

    std::vector<unsigned char> decrypted(byteCount);
    _ByteXOR(encoded.data(), decrypted.data(), byteCount, key);
    JString result;
    for (unsigned char value : decrypted) result += static_cast<char>(value);
    return result;
}
