/*
  ==============================================================================

  BEGIN_JUCE_MODULE_DECLARATION

   ID:                 grabber_cloud
   vendor:             Grabber Audio
   version:            1.0.0
   name:               Grabber Audio Cloud
   description:        The piece every Grabber Audio app uses to work away from home: the cloud settings shared by
                       the apps on a computer, which apps are installed, sounds found by their drive (not its letter),
                       and syncing with the Grabber Audio Cloud (offline first).
   dependencies:       juce_core, juce_cryptography
   minimumCppStandard: 17

  END_JUCE_MODULE_DECLARATION

  ==============================================================================
*/
#pragma once
#define GRABBER_CLOUD_H_INCLUDED

#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <optional>
#include <vector>

#include "ga_Settings.h"
#include "ga_Installed.h"
#include "ga_Drives.h"
#include "ga_Cloud.h"
