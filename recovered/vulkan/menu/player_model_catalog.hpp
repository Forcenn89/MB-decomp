#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cwctype>
#include <filesystem>
#ifndef _WIN32
#include <codecvt>
#include <locale>
#endif
#include <string>
#include <stdexcept>
#include <utility>
#include <vector>

namespace magebros::vulkan {

struct PlayerModelChoice {
    std::wstring name;
    std::filesystem::path directory;
    std::uint16_t standardBase=0;
};
struct PlayerModelSource {
    std::uint16_t resource=0;
    std::filesystem::path file;
};

class PlayerModelCatalog {
public:
    template<std::size_t N>
    PlayerModelCatalog(const std::filesystem::path& root,const std::array<const char*,N>& files,
                       std::vector<PlayerModelChoice> standards,bool exclusive)
        : entries_(std::move(standards)),exclusive_(exclusive) {
        if(entries_.empty())throw std::invalid_argument("A model catalog needs a standard choice.");
        selected_={{0,exclusive_&&entries_.size()>1?1u:0u}};
        std::error_code error;
        std::vector<PlayerModelChoice> custom;
        for(std::filesystem::directory_iterator it(root,error),end;!error&&it!=end;it.increment(error)){
            if(!it->is_directory(error)||error)continue;
            const auto directory=it->path();
#ifdef _WIN32
            const auto name=directory.filename().wstring();
#else
            std::wstring name;
            try{name=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(directory.filename().u8string());}
            catch(...){continue;}
#endif
            const auto key=Fold(name);
            if(std::any_of(entries_.begin(),entries_.end(),[&](const auto& entry){return Fold(entry.name)==key;}))continue;
            bool complete=true;
            for(const auto* pose:files){
                std::error_code fileError;
                if(!std::filesystem::is_regular_file(directory/pose,fileError)||fileError){
                    complete=false;break;
                }
            }
            if(complete)custom.push_back({name,directory,0});
        }
        std::sort(custom.begin(),custom.end(),[](const auto& a,const auto& b){
            return Fold(a.name)<Fold(b.name);
        });
        for(auto& entry:custom){
            if(std::none_of(entries_.begin(),entries_.end(),[&](const auto& old){
                return Fold(old.name)==Fold(entry.name);
            }))entries_.push_back(std::move(entry));
        }
    }

    const std::wstring& Name(unsigned player) const { return entries_.at(selected_.at(player)).name; }
    std::size_t Selection(unsigned player) const { return selected_.at(player); }
    std::size_t Count() const { return entries_.size(); }
    void ResetSelections() {
        selected_={{0,exclusive_&&entries_.size()>1?1u:0u}};
    }
    bool SelectNames(const std::array<std::wstring,2>& names) {
        std::array<std::size_t,2> next{};
        for(unsigned player=0;player<2;++player){
            const auto key=Fold(names[player]);
            const auto found=std::find_if(entries_.begin(),entries_.end(),[&](const auto& entry){
                return Fold(entry.name)==key;
            });
            if(found==entries_.end())return false;
            next[player]=static_cast<std::size_t>(found-entries_.begin());
        }
        if(exclusive_&&next[0]==next[1])return false;
        selected_=next;return true;
    }
    bool Select(unsigned player,std::size_t index) {
        if(player>=2||index>=entries_.size()||(exclusive_&&index==selected_[1-player]))return false;
        selected_[player]=index;return true;
    }
    bool Cycle(unsigned player,int direction) {
        if(player>=2||!direction)return false;
        const auto old=selected_[player];
        auto next=old;
        for(std::size_t tried=0;tried<entries_.size();++tried){
            next=direction>0?(next+1)%entries_.size():(next+entries_.size()-1)%entries_.size();
            if(!exclusive_||next!=selected_[1-player]){
                selected_[player]=next;return next!=old;
            }
        }
        return false;
    }

protected:
    const PlayerModelChoice& Entry(unsigned player) const {return entries_.at(selected_.at(player));}

private:
    static std::wstring Fold(std::wstring text) {
        for(auto& letter:text)letter=static_cast<wchar_t>(std::towlower(letter));
        return text;
    }
    std::vector<PlayerModelChoice> entries_;
    std::array<std::size_t,2> selected_{{0,1}};
    bool exclusive_=true;
};


} // namespace magebros::vulkan
