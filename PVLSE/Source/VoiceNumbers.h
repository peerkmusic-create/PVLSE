#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace pvlseVoice {
enum class Language { spanish, english };
namespace words {
using Text = std::string;
using Tokens = std::vector<Text>;
using Phrases = std::initializer_list<const char*>;

inline bool oneOf(const Text& value, Phrases choices) {
    return std::find(choices.begin(), choices.end(), value) != choices.end();
}
inline bool stripStart(Text& value, Phrases choices) {
    for (const auto* p : choices) {
        const Text phrase(p);
        if (value == phrase) {value.clear();return true;}
        if (value.compare(0, phrase.size()+1, phrase+" ") == 0) {
            value.erase(0, phrase.size()+1);return true;
        }
    }
    return false;
}
inline bool stripEnd(Text& value, Phrases choices) {
    for (const auto* p : choices) {
        const Text phrase = Text(" ") + p;
        if (value.size() >= phrase.size() && value.compare(value.size()-phrase.size(), phrase.size(), phrase)==0) {
            value.resize(value.size()-phrase.size());return true;
        }
    }
    return false;
}
inline Text join(const Tokens& tokens, size_t from, size_t to) {
    Text result;
    for (size_t i=from;i<to;++i) {
        if (i>from) result+=' ';
        result+=tokens[i];
    }
    return result;
}
inline bool digit(char ch) {return ch>='0' && ch<='9';}
inline bool digits(const Text& s) {return !s.empty() && std::all_of(s.begin(),s.end(),digit);}
inline Tokens tokenize(Text text) {
    for (const auto& pair : { std::pair{"Á","a"},{"É","e"},{"Í","i"},{"Ó","o"},{"Ú","u"},{"Ü","u"},{"Ñ","n"},
                              {"á","a"},{"é","e"},{"í","i"},{"ó","o"},{"ú","u"},{"ü","u"},{"ñ","n"},
                              {"♯","#"},{"♭","b"},{"−","-"},{"’","'"},{"¿",""},{"¡",""} }) {
        size_t pos=0;
        while ((pos=text.find(pair.first,pos))!=Text::npos) text.replace(pos,Text(pair.first).size(),pair.second);
    }
    Tokens result;
    Text word;
    auto finish=[&] {if(!word.empty()) {result.push_back(word);word.clear();}};
    for (size_t i=0;i<text.size();++i) {
        auto c=text[i];
        if (c>='A'&&c<='Z') c=static_cast<char>(c-'A'+'a');
        if ((c=='.'||c==',') && i>0 && i+1<text.size() && digit(text[i-1]) && digit(text[i+1])) {
            word+=c;
        } else if (digit(c)) {
            if (!word.empty() && !(digit(word.back()) || word.back()=='.' || word.back()==',')) finish();
            word+=c;
        } else if ((c>='a'&&c<='z')||c=='#'||c=='\'') {
            if (!word.empty() && digit(word.back())) finish();
            word+=c;
        } else if (c=='%') {
            finish();result.emplace_back("%");
        } else if (c=='-' && ((i+1<text.size()&&digit(text[i+1])) || ((i==0||text[i-1]==' ')&&i+1<text.size()&&text[i+1]==' '))) {
            finish();result.emplace_back("-");
        } else if (c==','||c==';'||c=='.'||c=='!'||c=='?'||c=='|') {
            finish();if(!result.empty()&&result.back()!="|")result.emplace_back("|");
        } else if (c==' '||c=='-'||c=='\t'||c=='\n'||c=='\r') finish();
        else {finish();result.emplace_back("?");}
    }
    finish();
    while (!result.empty() && result.back()=="|")result.pop_back();
    return result;
}

inline const std::map<Text,int>& numbers(Language lang) {
    static const std::map<Text,int> es{
        {"cero",0},{"un",1},{"uno",1},{"una",1},{"dos",2},{"tres",3},{"cuatro",4},{"cinco",5},{"seis",6},{"siete",7},{"ocho",8},{"nueve",9},
        {"diez",10},{"once",11},{"doce",12},{"trece",13},{"catorce",14},{"quince",15},{"dieciseis",16},{"diecisiete",17},{"dieciocho",18},{"diecinueve",19},
        {"veinte",20},{"veintiuno",21},{"veintiun",21},{"veintidos",22},{"veintitres",23},{"veinticuatro",24},{"veinticinco",25},{"veintiseis",26},{"veintisiete",27},{"veintiocho",28},{"veintinueve",29},
        {"treinta",30},{"cuarenta",40},{"cincuenta",50},{"sesenta",60},{"setenta",70},{"ochenta",80},{"noventa",90},
        {"cien",100},{"ciento",100},{"doscientos",200},{"trescientos",300},{"cuatrocientos",400},{"quinientos",500},{"seiscientos",600},{"setecientos",700},{"ochocientos",800},{"novecientos",900}};
    static const std::map<Text,int> en{
        {"zero",0},{"oh",0},{"one",1},{"two",2},{"three",3},{"four",4},{"five",5},{"six",6},{"seven",7},{"eight",8},{"nine",9},
        {"ten",10},{"eleven",11},{"twelve",12},{"thirteen",13},{"fourteen",14},{"fifteen",15},{"sixteen",16},{"seventeen",17},{"eighteen",18},{"nineteen",19},
        {"twenty",20},{"thirty",30},{"forty",40},{"fifty",50},{"sixty",60},{"seventy",70},{"eighty",80},{"ninety",90}};
    return lang==Language::spanish?es:en;
}

inline int small(const Text& s, Language lang) {
    if (s.size()<=3&&digits(s))return std::stoi(s);
    const auto& table=numbers(lang);
    auto found=table.find(s);
    return found==table.end()?-1:found->second;
}
inline int belowThousand(const Tokens& t,size_t a,size_t b,Language lang) {
    if(a>=b)return -1;
    const bool es=lang==Language::spanish;
    int head=0, first=small(t[a],lang);
    if(es&&first>=100&&first%100==0) {head=first;++a;}
    else if(!es && a+1<b && t[a+1]=="hundred" && ((first>=1&&first<=9)||t[a]=="a")) {
        head=100*(t[a]=="a"?1:first);a+=2;
        if(a<b && t[a]=="and") {if(++a==b)return -1;}
    }
    if(a==b)return head;
    first=small(t[a++],lang);
    if(first<0 || (head && first>=100))return -1;
    if(a==b)return head+first;
    if(first<20||first>90||first%10)return -1;
    if(es) {if(t[a]!="y")return -1;++a;}
    if(a+1!=b)return -1;
    const int unit=small(t[a],lang);
    return unit>0&&unit<10?head+first+unit:-1;
}

inline int whole(const Tokens& t,size_t a,size_t b, Language lang) {
    if(a>=b)return -1;
    const bool es=lang==Language::spanish;
    auto pos=a;while(pos<b && t[pos]!=(es?"mil":"thousand"))++pos;
    if(pos==b)return belowThousand(t,a,b,lang);
    int prefix=es&&pos==a?1:belowThousand(t,a,pos,lang);
    if(!es && pos==a+1 && t[a]=="a")prefix=1;
    if(prefix<=0)return -1;
    auto i=pos+1;
    if(i==b)return prefix*1000;
    if(!es&&t[i]=="and")++i;
    const auto suffix=belowThousand(t,i,b,lang);
    return suffix<0?-1:prefix*1000+suffix;
}

inline std::optional<double> literal(const Text& s,Language lang) {
    if(s.size()>16||s.empty()||!digit(s.front())||!digit(s.back()))return {};
    Text clean;
    const char thousands=lang==Language::spanish?'.':',';
    const char decimal=lang==Language::spanish?',':'.';
    bool seenDecimal=false, hasGroups=false;
    size_t run=0;
    for(size_t i=0;i<s.size();++i) {
        const auto c=s[i];
        if(digit(c)){clean+=c;++run;continue;}
        if(!run || (c!=decimal&&c!=thousands) || (hasGroups&&run!=3) || seenDecimal)return {};
        bool grouping=c==thousands;
        // A decimal dot is also common in Spanish technical transcriptions (2.5 kHz).
        if(grouping&&lang==Language::spanish&&!hasGroups && s.find_first_of(".,",i+1)==Text::npos && s.size()-i-1!=3)grouping=false;
        if(grouping){if(run>3)return {};hasGroups=true;}
        else {seenDecimal=true;clean+='.';}
        run=0;
    }
    if(hasGroups&&!seenDecimal&&run!=3)return {};
    // The string is bounded and validated above. Avoid dependence on the process locale.
    double value=0, scale=1;
    for(char c:clean) {
        if(c=='.'){scale=.1;continue;}
        if(scale==1)value=value*10+c-'0';
        else {value+=(c-'0')*scale;scale*=.1;}
    }
    return value;
}
inline std::optional<double> number(const Tokens& t,size_t a,size_t b,Language lang) {
    if(a>=b)return {};
    if(a+1==b)if(auto v=literal(t[a],lang))return v;
    const bool es=lang==Language::spanish;
    auto pos=a;while(pos<b && !(es?oneOf(t[pos],{"coma","punto"}):t[pos]=="point"))++pos;
    const int integer=whole(t,a,pos,lang);
    if(integer<0)return {};
    if(pos==b)return integer;
    if(pos+1==b)return {};
    Text fraction;
    for(auto i=pos+1;i<b;++i) {
        if(digits(t[i])){fraction+=t[i];continue;}
        const int n=small(t[i],lang);
        if(n<0||n>9) {
            if (i!=pos+1)return {};
            const int decimal=whole(t,i,b,lang);
            if(decimal<=9||decimal>=1000)return {};
            fraction=std::to_string(decimal);break;
        }
        fraction+=static_cast<char>('0'+n);
    }
    return literal(std::to_string(integer)+(es?",":".")+fraction,lang);
}

}

inline std::optional<double> parseNumberText(const std::string& value,bool english) {
    auto t=words::tokenize(value);
    return words::number(t,0,t.size(),english?Language::english:Language::spanish);
}
}
