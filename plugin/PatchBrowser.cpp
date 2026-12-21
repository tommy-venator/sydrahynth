#include "PatchBrowser.h"

#include "HydraProcessor.h"
#include "Theme.h"

namespace {
const juce::Colour kText = theme::text, kDim = theme::dim;
}  // namespace

PatchBrowser::PatchBrowser(HydraProcessor& processor) : processor_(processor) {
    current_.setText("Patches", juce::dontSendNotification);
    current_.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    current_.setColour(juce::Label::textColourId, kText);
    addAndMakeVisible(current_);
    for (int b = 0; b < Patches::kBanks; ++b) {
        juce::TextButton& button = bankButtons_[static_cast<std::size_t>(b)];
        button.setButtonText(juce::String::charToString(static_cast<juce::juce_wchar>('A' + b)));
        button.setClickingTogglesState(true);
        button.setRadioGroupId(1);
        button.onClick = [this, b] { showBank(b); };
        addAndMakeVisible(button);
    }
    bankButtons_[0].setToggleState(true, juce::dontSendNotification);
    list_.setModel(this);
    list_.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list_.setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    list_.setOutlineThickness(0);
    list_.setRowHeight(26);
    addAndMakeVisible(list_);
    loadBank_.setTooltip("Send the patches of a .hydra bank (or a .patch) to the shown bank of the instrument");
    loadBank_.onClick = [this] { chooseBank(); };
    addAndMakeVisible(loadBank_);
    timerCallback();
    startTimerHz(10);
}

PatchBrowser::~PatchBrowser() = default;

void PatchBrowser::paint(juce::Graphics& g) {
    g.setGradientFill(juce::ColourGradient(theme::ground1.brighter(0.08f), 0, 0, theme::ground0, 0, static_cast<float>(getHeight()), false));
    g.fillAll();
    g.setColour(juce::Colours::white.withAlpha(0.09f));
    g.fillRect(getWidth() - 1, 0, 1, getHeight());
    // The list sits in a pane of its own.
    theme::glassPane(g, list_.getBounds().toFloat().expanded(3), 12, 0.7f);
}

void PatchBrowser::resized() {
    auto area = getLocalBounds().reduced(12, 10);
    current_.setBounds(area.removeFromTop(26));
    area.removeFromTop(8);
    auto banks = area.removeFromTop(28);
    const int width = banks.getWidth() / Patches::kBanks;
    for (auto& button : bankButtons_)
        button.setBounds(banks.removeFromLeft(width).reduced(2, 0));
    area.removeFromTop(12);
    loadBank_.setBounds(area.removeFromBottom(30));
    area.removeFromBottom(12);
    list_.setBounds(area.reduced(3));
}

juce::String PatchBrowser::slotName(int bank, int slot) {
    return juce::String::charToString(static_cast<juce::juce_wchar>('A' + bank)) + juce::String(slot + 1).paddedLeft('0', 3);
}

void PatchBrowser::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    const std::string& name = patches_.names[static_cast<std::size_t>(bank_ * Patches::kSlots + row)];
    if (selected) {
        const juce::Rectangle<float> r(3.0f, 1.0f, static_cast<float>(width) - 6.0f, static_cast<float>(height) - 2.0f);
        g.setGradientFill(juce::ColourGradient(theme::accent.withAlpha(0.26f), r.getX(), 0, theme::accent2.withAlpha(0.14f), r.getRight(), 0, false));
        g.fillRoundedRectangle(r, 7);
        g.setColour(theme::accent);
        g.fillRoundedRectangle(r.getX(), r.getY() + 5, 3.0f, r.getHeight() - 10, 1.5f);
    } else if (row % 2) {
        g.setColour(juce::Colours::white.withAlpha(0.025f));
        g.fillRoundedRectangle(3.0f, 1.0f, static_cast<float>(width) - 6.0f, static_cast<float>(height) - 2.0f, 7);
    }
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold).withKerningFactor(0.05f));
    g.setColour(selected ? theme::accent : kDim);
    g.drawText(slotName(bank_, row), 12, 0, 46, height, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(14.0f, selected ? juce::Font::bold : juce::Font::plain));
    g.setColour(name.empty() ? kDim.withAlpha(0.6f) : selected ? juce::Colours::white : kText);
    g.drawText(name.empty() ? juce::String("(empty)") : juce::String(name), 60, 0, width - 68, height,
               juce::Justification::centredLeft, true);
}

void PatchBrowser::selectedRowsChanged(int lastRowSelected) {
    if (updating_ || lastRowSelected < 0)
        return;
    const int index = bank_ * Patches::kSlots + lastRowSelected;
    if (patches_.names[static_cast<std::size_t>(index)].empty() || !live_) {
        markCurrent();  // a blank slot cannot be selected (it would load silence)
        return;
    }
    if (index != patches_.current)
        processor_.selectPatch(bank_, lastRowSelected);
}

void PatchBrowser::showBank(int bank) {
    bank_ = bank;
    bankButtons_[static_cast<std::size_t>(bank)].setToggleState(true, juce::dontSendNotification);
    list_.updateContent();
    markCurrent();
    list_.repaint();
}

// Selects the current patch's row (when its bank is shown) without selecting it again.
void PatchBrowser::markCurrent() {
    updating_ = true;
    if (patches_.current >= 0 && patches_.current / Patches::kSlots == bank_)
        list_.selectRow(patches_.current % Patches::kSlots);
    else
        list_.deselectAllRows();
    updating_ = false;
}

void PatchBrowser::timerCallback() {
    if (!processor_.readPatches(patches_, generation_))
        return;
    live_ = true;
    current_.setText(patches_.current < 0 ? juce::String("No patch loaded")
                                          : slotName(patches_.current / Patches::kSlots, patches_.current % Patches::kSlots) +
                                                "  " + patches_.currentName,
                     juce::dontSendNotification);
    if (patches_.current != lastCurrent_ && patches_.current >= 0) {
        lastCurrent_ = patches_.current;
        showBank(patches_.current / Patches::kSlots);  // follow patch changes made on the panel
        return;
    }
    list_.updateContent();
    markCurrent();
    list_.repaint();
}

void PatchBrowser::chooseBank() {
    chooser_ = std::make_unique<juce::FileChooser>("Bank (.hydra) or patch (.patch)", juce::File(), "*.hydra;*.patch");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this](const juce::FileChooser& chooser) {
                              const juce::File file = chooser.getResult();
                              if (!file.existsAsFile())
                                  return;
                              const int bank = bank_;
                              const juce::String bankName = juce::String::charToString(static_cast<juce::juce_wchar>('A' + bank));
                              juce::AlertWindow::showOkCancelBox(
                                  juce::MessageBoxIconType::QuestionIcon, "Load bank",
                                  "Send " + file.getFileName() + " to bank " + bankName + "? Patches in the same slots are overwritten.",
                                  "Load", "Cancel", this, juce::ModalCallbackFunction::create([this, file, bank](int result) {
                                      if (result != 1)
                                          return;
                                      const juce::String error = processor_.loadBank(file, bank);
                                      if (error.isNotEmpty())
                                          juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Load bank", error);
                                  }));
                          });
}
