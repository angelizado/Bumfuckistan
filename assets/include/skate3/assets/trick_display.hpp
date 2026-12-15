// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "skate3/assets/apt_renderer.hpp"
#include <array>
#include <set>

namespace skate3::assets {
// Published scoring state, not pad/gesture recognition. The backend owns names,
// awards, timers and event edges; this class only runs the original HUD movie.
struct TrickDisplayInput {
    bool available=false;
    int sequence_score{},line_score{},sequence_timer{};
    float line_time{},line_capacity{},multiplier=1.f;
    bool clean{},sketchy{};
    std::array<bool,4> stance{};
    std::string localized_trick_name;
    std::array<AptValue,5> metrics{};
    std::vector<AptValue> context_tricks;
    // ==== HUD Style ==== the same popups as Skate 2's trickdisplay2 asks for them (it writes the text itself): [count, then per entry
    // on, kind (0 big trick, 1 context), threshold type, achievement (0 big, 1 huge), measurement, entity group, is entity, objects, context type (0 Over)]
    std::vector<AptValue> context_tricks_skate2;
};
struct TrickDisplayEvents { bool new_trick{},modified_trick{},close_tricks{},context_changed{}; }; // context_changed: TrickDisplay.ContextTrickDone
class TrickDisplayScreen final:public AptHost {
public:
    explicit TrickDisplayScreen(std::shared_ptr<const AptMovieContext>);
    ~TrickDisplayScreen() override;
    void publish(TrickDisplayInput,TrickDisplayEvents={});
    void update(double seconds);
    void render(std::vector<render::UiVertex>&,std::vector<render::UiBatch>&)const;
    AptPlayer* player()const{return player_.get();}
    std::string localize(std::string_view key)const; // the movie's localisation table (ASCII), the key itself when absent
    const std::set<std::string>& missing()const{return missing_;}
    AptValue global(std::string_view)override;
    AptValue invoke(const AptValue&,std::string_view,std::span<const AptValue>)override;
    // ==== HUD Style ==== Game Settings' units for Skate 2's distance text (HUDComponents.TrickDisplay_GetFormatDistance): true = feet
    std::function<bool()> imperial;
    bool skate1()const{return skate1_;} // Skate 1's trick display (hudComponents/trickdisplay), driven its own way
    std::string_view source()const{return movie_&&movie_->asset?std::string_view(movie_->asset->source):std::string_view{};} // the movie's
private:
    void call(std::string_view);
    void report();
    std::size_t reported_{};
    bool trace_{};
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    TrickDisplayInput input_;
    double clock_{};
    std::set<std::string> missing_;
    bool skate1_{},new_trick_{},foreign_{};
    // ==== HUD Style ==== Skate 1's banking: the landed sequence's score while its end shows (its Update counts 90 frames, then Clear)
    static constexpr double kSkate1BankSeconds=1.5;
    int bank_score_{};
    double bank_seconds_{};
};
}
