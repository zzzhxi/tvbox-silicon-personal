import Foundation
import Testing
import TVMedia
@testable import TVCore

@Test func musicScenesAreDistinctAndUseSupportedControls() {
    var configurations: [MusicSoundSettings] = []
    for scene in MusicSoundScene.allCases {
        var settings = MusicSoundSettings()
        settings.applyScene(scene)
        #expect(settings.activeScene == scene)
        #expect(settings.canRestoreBeforeScene)
        #expect(settings.equalizer && settings.shapes)
        #expect(settings.curve.bands.count == 10)
        #expect(settings.curve.bands.allSatisfy { (-12.0...12.0).contains($0) })
        #expect((0.0...1.0).contains(settings.bass))
        #expect((0.0...1.0).contains(settings.vocal))
        #expect((0.0...2.0).contains(settings.width))
        #expect(!configurations.contains(settings))
        configurations.append(settings)
    }
}

@Test func musicSceneSwitchAndManualEditsKeepTheOriginalTone() {
    var original = MusicSoundSettings()
    original.equalizer = true
    original.curve = MusicEqualizerCurve(bands: [1, 2, 3], preamp: -2)
    original.preset = "custom.test"
    original.bass = 0.3
    original.crossfeed = 0.4
    original.width = 1.1
    original.levelling = true
    original.crossfadeSeconds = 4
    var settings = original
    settings.applyScene(.vinyl)
    settings.applyScene(.live)
    #expect(settings.levelling && settings.crossfadeSeconds == 4)
    settings.vocal = 0.2
    settings.crossfade = true
    #expect(settings.activeScene == nil && settings.sceneProcessor == .live)
    #expect(settings.canRestoreBeforeScene)
    let restored = settings.restoreBeforeScene()
    original.crossfade = true
    #expect(restored)
    #expect(settings == original)
    #expect(!settings.canRestoreBeforeScene)
}

@Test func musicSceneRoundTripRestoresTransparentDefaults() throws {
    var settings = MusicSoundSettings()
    settings.applyScene(.cleanVocal)
    let data = try JSONEncoder().encode(settings)
    var reopened = try JSONDecoder().decode(MusicSoundSettings.self, from: data)
    #expect(reopened.activeScene == .cleanVocal)
    let restored = reopened.restoreBeforeScene()
    #expect(restored)
    #expect(reopened == MusicSoundSettings())
    #expect(!reopened.processes)
}

@Test func musicScenesDoNotNeedNewFieldsInExistingPreferences() throws {
    let old = Data(#"{"equalizer":false,"bass":0.2,"width":1.1,"levelling":true}"#.utf8)
    var settings = try JSONDecoder().decode(MusicSoundSettings.self, from: old)
    #expect(settings.bass == 0.2 && settings.width == 1.1 && settings.levelling)
    #expect(settings.activeScene == nil && !settings.canRestoreBeforeScene)
    let restored = settings.restoreBeforeScene()
    #expect(!restored)
}

@Test func musicScenesUseAutomaticHeadroomAndLimiter() {
    for scene in MusicSoundScene.allCases {
        var settings = MusicSoundSettings()
        settings.applyScene(scene)
        for rate in [44_100.0, 48_000, 96_000] {
            let parameters = MusicEqualizerDesign.parameters(settings, rate: rate)
            #expect(parameters.active == 1 && parameters.limit == 1)
            #expect(parameters.gain_db.isFinite && parameters.gain_db <= 0)
            #expect(parameters.ceiling.isFinite && parameters.ceiling > 0)
        }
    }
}

@Test func musicSceneStagesFollowSceneAndCanBeRestored() {
    var s = MusicSoundSettings()
    for scene in MusicSoundScene.allCases {
        s.applyScene(scene)
        s.equalizer = false
        s.bass = 0
        s.vocal = 0
        s.crossfeed = 0
        s.width = 1
        let p = MusicEqualizerDesign.parameters(s)
        #expect(s.shapes && p.active == 1 && p.limit == 1)
        #expect((p.scene_vinyl > 0) == (scene == .vinyl))
        #expect((p.scene_room > 0) == (scene == .live))
        #expect((p.scene_voice > 0) == (scene == .cleanVocal))
    }
    let restored = s.restoreBeforeScene()
    #expect(restored)
    let p = MusicEqualizerDesign.parameters(s)
    #expect(p.active == 0 && p.scene_vinyl == 0 && p.scene_room == 0 && p.scene_voice == 0)
}
