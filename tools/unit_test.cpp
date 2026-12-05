#include "promptpay.h"
#include "lao_number.h"
#include <cstdio>
int fails=0;
void eq(const std::string& got,const std::string& exp,const char* what){bool ok=got==exp;if(!ok)fails++;printf("%s %-28s got=%s%s%s\n",ok?"PASS":"FAIL",what,got.c_str(),ok?"":" exp=",ok?"":exp.c_str());}
std::string words(uint64_t n){std::string s;for(auto&w:lao::numberClips(n))s+=(s.empty()?"":" ")+w;return s;}
int main(){
 // PromptPay reference vectors (promptpay-qr npm package)
 eq(promptpay::buildPayload("000-000-0000",4.22),"00020101021229370016A000000677010111011300660000000005802TH530376454044.226304E469","promptpay dynamic");
 eq(promptpay::buildPayload("1111111111111",0),"00020101021129370016A000000677010111021311111111111115802TH530376463047B5A","promptpay static id");
 // EMV template: static QR + amount must equal the dynamic reference
 std::string stat=promptpay::buildPayload("0000000000",0);
 eq(emv::withAmount(stat,4.22,2),"00020101021229370016A000000677010111011300660000000005802TH530376454044.226304E469","emv inject = reference");
 eq(emv::withAmount(" "+stat+"\n",4.22,2),"00020101021229370016A000000677010111011300660000000005802TH530376454044.226304E469","emv inject trims");
 // re-injecting into an already-dynamic QR replaces the amount
 eq(emv::withAmount(emv::withAmount(stat,99,2),4.22,2),"00020101021229370016A000000677010111011300660000000005802TH530376454044.226304E469","emv replace amount");
 eq(emv::isValid("hello")?"1":"0","0","emv rejects junk");
 // LAK, 0 decimals, currency 418
 std::string lak="00020101021138570012A0050000000201030000105BCEL10115001234567890125303418"+std::string("5802LA5907MY SHOP6304");
 lak += "0000"; // wrong crc on purpose - template CRC is recomputed
 std::string out=emv::withAmount(lak,35000,0);
 eq(emv::tag(out,"54"),"35000","lak amount 0 decimals");
 eq(emv::tag(out,"01"),"12","lak dynamic flag");
 eq(out.substr(out.size()-8,4),"6304","crc tag at end");
 // Lao numbers
 eq(words(35000),"3 10 5 1000","35,000");
 eq(words(5000),"5 1000","5,000");
 eq(words(21),"20 et","21");
 eq(words(11),"10 et","11");
 eq(words(101),"1 100 et","101");
 eq(words(250000),"2 100 5 10 1000","250,000");
 eq(words(1500000),"1 1000000 5 100 1000","1,500,000");
 eq(words(12345),"10 2 1000 3 100 4 10 5","12,345");
 eq(words(0),"0","0");
 printf("%d failures\n",fails);return fails;}
