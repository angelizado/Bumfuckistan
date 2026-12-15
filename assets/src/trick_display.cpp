// SPDX-License-Identifier: GPL-3.0-only
// Original trickdisplay2 APT script API. Read-only Rust hud_runtime.rs provides
// an independent API cross-check; no gesture-based awards or host-drawn art.
#include "skate3/assets/trick_display.hpp"
#include "skate3/assets/apt_script.hpp"
#include "skate3/assets/fe_format.hpp"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
namespace skate3::assets {
namespace {
std::string number(int value){
    auto digits=std::to_string(value);
    const auto first=value<0?1u:0u;
    for(std::size_t i=digits.size();i>first+3;){i-=3;digits.insert(i,1,',');}
    return digits;
}
AptValue array(std::vector<AptValue> v){return AptValue::of(AptScript::make_array(std::move(v)));}
bool ends_nocase(std::string_view text,std::string_view tail){
    if(text.size()<tail.size())return false;
    for(std::size_t i=0;i<tail.size();++i){
        char c=text[text.size()-tail.size()+i];if(c=='\\')c='/';
        if(std::tolower(static_cast<unsigned char>(c))!=tail[i])return false;
    }
    return true;
}
}
TrickDisplayScreen::TrickDisplayScreen(std::shared_ptr<const AptMovieContext> movie):movie_(std::move(movie)){
    if(!movie_)throw std::runtime_error("Original trickdisplay2 movie missing");
    // ==== HUD Style ==== (hud_style.hpp; research/modding/HUD_STYLE.md) Skate 1's trick display is hudComponents/trickdisplay (a
    // component of Skate 1's hudbase); Skate 2's is trickdisplay2 with Skate 3's controller
    foreign_=movie_->asset&&movie_->asset->source.starts_with("[Skate ");
    skate1_=movie_->asset&&ends_nocase(movie_->asset->source,"hudcomponents/trickdisplay.apt");
    if(foreign_){char* e=nullptr;std::size_t n=0;trace_=_dupenv_s(&e,&n,"SKATE3_HUD_STYLE_TRACE")==0&&e;std::free(e);} // calls and natives (checks)
    player_=std::make_unique<AptPlayer>(movie_,this);
    if(screen_.is_undefined())screen_=player_->variable(player_->root(),"screen");
    if(screen_.is_undefined())throw std::runtime_error("Original trickdisplay2 controller missing");
    if(skate1_)return; // hidden until Show(true) (render() draws nothing while unavailable)
    const AptValue show[]={AptValue::of(false)};player_->call_method(screen_,"ScreenShow",show);player_->flush_actions();
}
TrickDisplayScreen::~TrickDisplayScreen()=default;
void TrickDisplayScreen::call(std::string_view method){
    const auto result=player_->call_method(screen_,method,{});player_->flush_actions();report();
    if(trace_)std::cout<<"HUD_STYLE_TRACE call "<<method<<" -> kind "<<static_cast<int>(result.kind)<<"\n";}
// ==== HUD Style ==== a Skate 2 / Skate 1 movie's script warnings in the log, each once (its natives and calls are not Skate 3's)
void TrickDisplayScreen::report(){
    if(!foreign_)return;
    const auto& w=player_->warnings();
    for(;reported_<w.size();++reported_)std::cout<<"HUD_STYLE "<<movie_->asset->source<<": "<<w[reported_]<<"\n";
}
void TrickDisplayScreen::publish(TrickDisplayInput next,TrickDisplayEvents events){
    const auto previous=std::move(input_);input_=std::move(next);
    if(skate1_){
        // ==== HUD Style ==== Skate 1: the calls Skate 1's TrickDisplayManager (fe/hud/trickdisplaymanager.cpp) makes through hudbase's
        // HUDHooks: Show (HUDHooks.Show / CloseTrickDisplay), RefreshTrickDisplay = UpdateDisplay (a new trick, or the trick changed:
        // GetCurrentTrickMetrics [4] says which), UpdateStance, and at the sequence's end (EndSequence) ActivateTrickScoring. The
        // scores, line bar and multiplier the component's own Update polls each frame (onEnterFrame).
        // Skate 3's published sequence score builds in the air and goes to 0 when the sequence ends (the line score taking it);
        // Skate 1 banks at EndSequence with its score still up. So the end of a scored sequence is EndSequence (ActivateTrickScoring),
        // the ended sequence's score kept for its 90-frame show (kSkate1BankSeconds). Skate 1's bail animation (WipeOut) is not
        // played: the published state does not say which ends are bails.
        if(previous.available!=input_.available){const AptValue args[]={AptValue::of(input_.available)};player_->call_method(screen_,"Show",args);player_->flush_actions();}
        if(!input_.available)return;
        if(events.new_trick||events.modified_trick){new_trick_=events.new_trick;bank_seconds_=0.0;call("UpdateDisplay");new_trick_=false;}
        if(previous.available&&previous.stance!=input_.stance)call("UpdateStance");
        if(previous.available&&previous.sequence_score>0&&input_.sequence_score==0){
            bank_score_=previous.sequence_score;bank_seconds_=kSkate1BankSeconds;call("ActivateTrickScoring");}
        return;
    }
    if(previous.available!=input_.available){const AptValue args[]={AptValue::of(input_.available)};player_->call_method(screen_,"ScreenShow",args);player_->flush_actions();}
    if(!input_.available)return;
    if(!previous.available||previous.multiplier!=input_.multiplier)call("UpdateMultiplier");
    if(!previous.available||previous.sequence_score!=input_.sequence_score||previous.line_score!=input_.line_score||previous.sequence_timer!=input_.sequence_timer||previous.clean!=input_.clean||previous.sketchy!=input_.sketchy)call("UpdateTrickScoring");
    if(!previous.available||previous.stance!=input_.stance)call("UpdateStance");
    if(events.new_trick)call("RefreshTrickName");else if(events.modified_trick)call("CurrentTrickModified");
    if(events.close_tricks)call("CloseTrickDisplay");
    if(events.context_changed)call("ContextTrickDone"); // big-trick / entity popups (TrickDisplay_GetAllTrickData)
    // Original SetState event 11. Do not re-seek the timer at every render tick:
    // its gotoAndPlay must advance between changes of the integer timer sample.
    if(!previous.available||std::trunc(previous.line_time)!=std::trunc(input_.line_time)||previous.line_score!=input_.line_score)call("UpdateLineDisplay");
}
std::string TrickDisplayScreen::localize(std::string_view key)const{
    if(movie_&&movie_->localization)if(auto s=movie_->localization->find(key)){std::string out;for(char16_t c:*s)out.push_back(c<128?static_cast<char>(c):'?');return out;}
    return std::string(key);
}
void TrickDisplayScreen::update(double seconds){
    const auto step=std::max(1u,player_->milliseconds_per_frame())/1000.;clock_+=std::max(0.,seconds);
    for(int n=0;clock_>=step&&n<16;++n){clock_-=step;player_->advance();}
    bank_seconds_=std::max(0.0,bank_seconds_-std::max(0.,seconds));
    report();
}
void TrickDisplayScreen::render(std::vector<render::UiVertex>& v,std::vector<render::UiBatch>& b)const{if(input_.available)player_->render(v,b);}
AptValue TrickDisplayScreen::global(std::string_view name){
    for(const char* object:{"ScreenManager","TrickDisplay","Tricks","HUDComponents","FELanguage","Stats","Audio"})if(name==object)return AptValue::path("_global."+std::string(name));
    if(name=="Screen_EdgeOffset")return AptValue::of(apt_hud_edge_offset());
    // ==== HUD Style ==== the enums Skate 2's trickdisplay2 compares the popup facts with (context_tricks_skate2): the port's numbering
    static constexpr std::string_view thresholds[]={"ManualLength","GrindLength","PowerslideLength","HandplantHeight","GrabTime","AirTime",
        "AirHorizontalDistance","AirHeight","AirStepUp","AirStepDown","SequenceSize","GrassGap","StairGap","HighGap","VeryHighGap"};
    static constexpr std::string_view groups[]={"Pedestrian","Vehicle","Skater","DynamicObject","StaticObject"};
    if(!foreign_)return {};
    for(int i=0;i<15;++i)if(name.starts_with("eScoreThresholdType_")&&name.substr(20)==thresholds[i])return AptValue::of(static_cast<double>(i));
    for(int i=0;i<5;++i)if(name.starts_with("eContextEntityGroup_")&&name.substr(20)==groups[i])return AptValue::of(static_cast<double>(i));
    if(name=="eScoreThreshold_Big")return AptValue::of(0.0);
    if(name=="eScoreThreshold_Huge")return AptValue::of(1.0);
    return {};
}
AptValue TrickDisplayScreen::invoke(const AptValue& object,std::string_view method,std::span<const AptValue> args){
    if(object.text=="_global.ScreenManager"&&method=="OnLoaded"){if(args.size()>1)screen_=args[1];return {};}
    if(object.text=="_global.FELanguage"&&method=="GetLanguage")return AptValue::of(apt_language());
    // ==== HUD Style ==== Skate 2's popup words: GetLocalizedFormatString(id, 0) a big trick's label, which the movie follows with its
    // value (Skate 3's "Tricks in Sequence {0:d}" = Skate 2's "Tricks in Sequence" + the slot, so the slot is dropped), and
    // GetLocaleText(id) "Over:" and the entity group (the movie adds the '#' itself)
    if(object.text=="_global.FELanguage"&&(method=="GetLocalizedFormatString"||method=="GetLocaleText")&&!args.empty()){
        const auto id=args[0].to_string();
        auto words=movie_->localization?fe_utf8(movie_->localization->find(id).value_or(std::u16string(id.begin(),id.end()))):id;
        if(const auto open=words.find('{');open!=std::string::npos)if(const auto close=words.find('}',open);close!=std::string::npos)words.erase(open,close-open+1);
        while(!words.empty()&&words.back()==' ')words.pop_back();
        return AptValue::of(method=="GetLocaleText"?words:"#"+words);
    }
    if(object.text=="_global.HUDComponents"&&method=="TrickDisplay_GetSequenceMultiplier")return AptValue::of(input_.multiplier);
    // ==== HUD Style ==== Skate 2's big-trick distance text (TrickDisplay_GetFormatDistance(metres)): as the game's stats write a distance
    // (stats_backend.cpp: one decimal, m, or ft at x3)
    if(object.text=="_global.HUDComponents"&&method=="TrickDisplay_GetFormatDistance"){
        const double metres=args.empty()?0.0:args[0].to_number();const bool feet=imperial&&imperial();
        char text[32];std::snprintf(text,sizeof text,"#%.1f %s",metres*(feet?3.0:1.0),feet?"ft":"m");return AptValue::of(std::string(text)); // the movie drops the first character (the '#')
    }
    if(trace_)std::cout<<"HUD_STYLE_TRACE native "<<object.text<<"."<<method<<" (sequence "<<input_.sequence_score<<" line "<<input_.line_score
                       <<" timer "<<input_.line_time<<"/"<<input_.line_capacity<<" x"<<input_.multiplier<<")\n";
    if(object.text=="_global.Tricks"){
        if(method=="GetLineTimerMaxPoints")return AptValue::of(input_.line_capacity);
        if(method=="GetLineTimeRemaining")return AptValue::of(std::trunc(input_.line_time));
        if(method=="GetLineScore")return AptValue::of(input_.line_score);
        // TU3 GetGeneralInfo 825C2D90, original UpdateTrickScoring consumes [2]
        // sketchy and [3] clean (not the inverse).
        if(method=="GetGeneralInfo")return array({AptValue::of(input_.sequence_score),AptValue::of(number(input_.sequence_score)),AptValue::of(input_.sketchy),AptValue::of(input_.clean),AptValue::of(input_.sequence_timer),AptValue::of(input_.line_score),AptValue::of(number(input_.line_score))});
        // ==== HUD Style ==== the same facts as Skate 2's and Skate 1's TrickDisplayCmdTranslator gave them one by one (Skate 1 source
        // fe/globalcmdtrans/trickdisplaycmdtranslator.cpp; Skate 3 folds them into GetGeneralInfo)
        // (Skate 1: the landed sequence's score while its banking shows, publish)
        const int sequence=skate1_&&input_.sequence_score==0&&bank_seconds_>0.0?bank_score_:input_.sequence_score;
        if(method=="GetCurrentSequenceScore")return AptValue::of(sequence);
        if(method=="GetFormattedCurrentSequenceScore")return AptValue::of(number(sequence));
        if(method=="GetFormatLineScore")return AptValue::of(number(input_.line_score));
        if(method=="IsSketchyLanding")return AptValue::of(input_.sketchy);
        if(skate1_){
            // Skate 1: the line bar is GetLineTimerPoints / GetLineTimerMaxPoints (the published line timer, as Skate 3's bar), its
            // multiplier floors at the thresholds (UpdateScoreHUD: 27 / 50 % of the bar at x1.5 / x2, so the thresholds are taken as
            // those shares of the line's capacity, INFERRED); Skate 3 has no momentum score. GetSequenceMultiplier is the label.
            if(method=="GetLineTimerPoints")return AptValue::of(std::trunc(input_.line_time));
            if(method=="GetLineTimerFirstThreshold")return AptValue::of(input_.line_capacity*0.27);
            if(method=="GetLineTimerSecondThreshold")return AptValue::of(input_.line_capacity*0.5);
            if(method=="GetLineTimerThirdThreshold")return AptValue::of(input_.line_capacity*0.75);
            if(method=="GetMomentumScore")return AptValue::of(0);
            if(method=="GetMomentumMaxPoints")return AptValue::of(1);
            if(method=="GetSequenceMultiplier")return AptValue::of(input_.multiplier>=3.f?"x3":input_.multiplier>=2.f?"x2":input_.multiplier>=1.5f?"x1.5":"x1");
            // [name, switch, fakie, wiped out, new trick] / [switch, fakie, can update]; Skate 1's names carry the '#' too
            const auto name=input_.localized_trick_name.empty()?AptValue::of(std::string()):AptValue::of("#"+input_.localized_trick_name);
            if(method=="GetCurrentTrickMetrics")return array({name,AptValue::of(input_.stance[0]),AptValue::of(input_.stance[1]),AptValue::of(false),AptValue::of(new_trick_)});
            if(method=="GetCurrentTrickStance")return array({AptValue::of(input_.stance[0]),AptValue::of(input_.stance[1]),AptValue::of(true)});
        }
        if(method=="GetCurrentTrickStance"){std::vector<AptValue> values;for(bool b:input_.stance)values.push_back(AptValue::of(b));return array(std::move(values));}
        if(method=="GetCurrentTrickName")return AptValue::of("#"+input_.localized_trick_name);
        if(method=="GetCurrentTrickMetrics"){std::vector<AptValue> values(input_.metrics.begin(),input_.metrics.end());values[0]=AptValue::of("#"+input_.localized_trick_name);return array(std::move(values));}
        if(method=="TrickDisplay_GetAllTrickData")return array(foreign_&&!skate1_?input_.context_tricks_skate2:input_.context_tricks);
    }
    if(object.text=="_global.Stats"&&method=="GetNewPersonalBests")return array({}); // ==== HUD Style ==== Skate 1: none
    if(object.text=="_global.Audio")return {};                                      // its personal-best sounds: none
    if(missing_.insert(object.text+"."+std::string(method)).second&&foreign_)
        std::cout<<"HUD_STYLE "<<movie_->asset->source<<" asks for "<<object.text<<"."<<method<<" (not answered)\n";
    return {};
}
}
