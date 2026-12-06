#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <juce_core/juce_core.h>

namespace coolsynth::ui
{
    class InterfaceModel;
}

/*
    The cards' pages of 8 as CLAP remote control pages (D216, D447, WP11 bundle 4): the same pages a learned
    controller's eight knobs hold (InterfaceModel::knobPagesOf). The Macros page first, then every filled card of both
    layers in the rack's order, then the master's effects; each card a section named as the panel heads it
    ("A · P2 Ladder"), its pages "Ladder 1", "Ladder 2"; a knob a page leaves blank is nullptr to the host. The page of
    the card the knobs follow is suggested. Bitwig reads the pages (5.0 Beta 5's notes, "CLAP Plug-ins: Can now share
    their remote control banks with Bitwig"); no other host is confirmed to. The list changes when a slot's type or a
    load changes it, and the host is told each time. Message thread.
*/
namespace coolsynth::plugin
{
    struct RemotePage
    {
        juce::String section;                     // "Macros", "A · P2 Ladder", "Master · F2 Reverb"
        juce::String name;                        // "Macros", "Ladder 1"
        std::uint32_t id = 0;                     // stable for as long as the page exists
        std::array<juce::String, 8> parameterIds; // empty: no parameter on that knob
    };

    /** Every page: the Macros page, each filled card of layer A, then of layer B, then the master's effects. */
    [[nodiscard]] std::vector<RemotePage> remotePages(const coolsynth::ui::InterfaceModel& model);

    /** The page the panel shows now, as an index into `pages`, or -1. */
    [[nodiscard]] int openRemotePage(const coolsynth::ui::InterfaceModel& model, const std::vector<RemotePage>& pages);

    /** Two lists the host would see the same: the same pages with the same parameters. */
    [[nodiscard]] bool samePages(const std::vector<RemotePage>& a, const std::vector<RemotePage>& b);
}
