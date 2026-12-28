#include "IniModel.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace ACCMenu;
int main(int argc,char** argv) {
    assert(argc==2);
    std::ifstream file(argv[1],std::ios::binary);
    assert(file);
    std::string source{std::istreambuf_iterator<char>(file),{}};
    Document d;
    std::string err,out;
    assert(Parse(source,d,err));
    assert(d.values==Defaults());
    assert(Patch(d,d.values,out,err)&&out==source);
    auto v=d.values;
    v[20]=0; // letterbox
    assert(Patch(d,v,out,err));
    auto expected=source;
    expected.replace(expected.find("bLetterBox=1"),12,"bLetterBox=0");
    assert(out==expected);
    Document changed;
    assert(Parse(out,changed,err)&&changed.values[20]==0);
    v=d.values; v[2]=1;
    assert(!Patch(d,v,out,err));
    v[3]=0;
    assert(!Patch(d,v,out,err));
    v[5]=0;
    assert(Patch(d,v,out,err));
    v=d.values;v[1]=0;
    assert(!Patch(d,v,out,err));
    v=d.values;v[0]=99;
    assert(!Patch(d,v,out,err));
    v=d.values;v[22]=0;
    assert(!Patch(d,v,out,err));
    v=d.values;v[11]=12.375;
    assert(Patch(d,v,out,err)&&Parse(out,changed,err)&&changed.values[11]==12.375);
    v=d.values;v[11]=-999.123;
    assert(!Patch(d,v,out,err));
    auto unknown=source+"\r\nUnknown=17 ; keep this\r\n[Other]\r\nbLetterBox=88\r\n";
    assert(Parse(unknown,changed,err));
    v=changed.values;v[20]=0;
    assert(Patch(changed,v,out,err));
    assert(out.find("Unknown=17 ; keep this")!=out.npos&&out.find("bLetterBox=88")!=out.npos);
    auto comment=source;
    comment.replace(comment.find("bLetterBox=1"),12,"bLetterBox = 1  ; custom");
    assert(Parse(comment,changed,err));
    v=changed.values;v[20]=0;
    assert(Patch(changed,v,out,err)&&out.find("bLetterBox = 0  ; custom")!=out.npos);
    assert(!Parse(source+"\r\nbLetterBox=1\r\n",changed,err));
    assert(!Parse(source+"\r\n[Settings]\r\n",changed,err));
    auto missing=source;missing.erase(missing.find("bLetterBox=1"),12);
    assert(!Parse(missing,changed,err));
    assert(Parse("\xEF\xBB\xBF"+source,changed,err));
    assert(Patch(changed,changed.values,out,err)&&out=="\xEF\xBB\xBF"+source);
    std::cout<<"PASS: 26 actual 2.4.9 settings; exact no-op, round-trip, validation, preservation, BOM, duplicate/missing checks.\n";
}
