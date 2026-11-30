// SPDX-License-Identifier: GPL-3.0+
#import "ARMSX2BridgeInternal.h"
#include "ImGui/StereoscopyOverlay.h"
#include "common/MemorySettingsInterface.h"
#include "common/SettingsWrapper.h"
#include "VMManager.h"
#include "Host.h"
#include "INISettingsInterface.h"
#include <memory>

@implementation ARMSX2Bridge (Stereoscopy)
+ (NSArray<NSDictionary<NSString *, id> *> *)stereoscopySettings
{
    MemorySettingsInterface defaults;
    SettingsSaveWrapper save(defaults);
    Pcsx2Config::GSOptions options;
    options.LoadSave(save);
    NSMutableArray* result = [NSMutableArray array];
    for (const auto& setting : StereoscopyOverlay::GetSettings()) {
        NSMutableArray* choices = [NSMutableArray array];
        if (setting.choices)
            for (size_t i = 0; setting.choices[i]; ++i) {
                if (std::string_view(setting.key) == "StereoMode" && i == 5) break;
                [choices addObject:ARMSX2NSStringFromStdString(setting.choices[i])];
            }
        [result addObject:@{@"key": ARMSX2NSStringFromStdString(setting.key),
            @"label": ARMSX2NSStringFromStdString(setting.label),
            @"group": ARMSX2NSStringFromStdString(setting.group),
            @"kind": @(static_cast<int>(setting.control)),
            @"minimum": @(setting.minimum), @"maximum": @(setting.maximum), @"step": @(setting.step),
            @"choices": choices,
            @"help": ARMSX2NSStringFromStdString(StereoscopyOverlay::GetDescription(setting.key)),
            @"default": ARMSX2NSStringFromStdString(defaults.GetStringValue("EmuCore/GS", setting.key))}];
    }
    return result;
}

+ (NSDictionary<NSString *, NSString *> *)stereoscopyValuesForISO:(NSString *)isoName perGame:(BOOL)perGame
{
    NSMutableDictionary* values = [NSMutableDictionary dictionary];
    std::unique_ptr<INISettingsInterface> game;
    if (perGame) {
        std::string serial;
        u32 crc = 0;
        if (!ARMSX2PerGameIdentityForISO(isoName, &serial, &crc)) return values;
        game = std::make_unique<INISettingsInterface>(ARMSX2PerGameSettingsPath(serial, crc));
        game->Load();
    }
    // Resolve the ISO identity and load its INI once for the entire settings screen.
    auto read = [&](NSString* key, NSString* fallback) {
        if (!perGame) {
            values[key] = [self getINIString:@"EmuCore/GS" key:key defaultValue:fallback];
        } else if (game->ContainsValue("EmuCore/GS", key.UTF8String)) {
            values[key] = ARMSX2NSStringFromStdString(game->GetStringValue("EmuCore/GS", key.UTF8String, fallback.UTF8String));
        }
    };
    for (NSDictionary* setting in [self stereoscopySettings])
        read(setting[@"key"], setting[@"default"]);
    read(@"StereoConvergenceCycleValues", @"10, 20, 30, 60, 120");
    return values;
}

+ (void)toggleStereoscopyOverlay
{
    Host::RunOnCPUThread([] { StereoscopyOverlay::Toggle(); });
}
+ (void)closeStereoscopyOverlay
{
    StereoscopyOverlay::RequestClose();
}
+ (void)cycleStereoConvergence
{
    Host::RunOnCPUThread([] { VMManager::CycleStereoConvergence(); });
}
@end
