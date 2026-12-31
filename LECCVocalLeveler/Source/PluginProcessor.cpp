#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorEditor* LeccProcessor::createEditor() { return new LeccEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LeccProcessor(); }
