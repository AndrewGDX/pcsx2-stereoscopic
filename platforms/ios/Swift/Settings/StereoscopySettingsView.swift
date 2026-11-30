// SPDX-License-Identifier: GPL-3.0+
import SwiftUI

struct StereoscopySetting: Identifiable {
    let raw: [String: Any]
    var id: String { raw["key"] as? String ?? "" }
    var label: String { raw["label"] as? String ?? id }
    var group: String { raw["group"] as? String ?? "" }
    var kind: Int { (raw["kind"] as? NSNumber)?.intValue ?? 0 }
    var minimum: Double { (raw["minimum"] as? NSNumber)?.doubleValue ?? 0 }
    var maximum: Double { (raw["maximum"] as? NSNumber)?.doubleValue ?? 1 }
    var step: Double { (raw["step"] as? NSNumber)?.doubleValue ?? 1 }
    var choices: [String] { raw["choices"] as? [String] ?? [] }
    var help: String { raw["help"] as? String ?? "" }
    var fallback: String { raw["default"] as? String ?? "" }
    @MainActor static let all: [StereoscopySetting] = ARMSX2Bridge.stereoscopySettings().map { StereoscopySetting(raw: $0) }
}

struct StereoscopySettingsSections: View {
    @Binding var values: [String: String]
    var perGame = false
    private let fields = StereoscopySetting.all
    private let inherited: [String: String] = ARMSX2Bridge.stereoscopyValues(forISO: nil, perGame: false)
    private var groups: [String] { fields.reduce(into: []) { if !$0.contains($1.group) { $0.append($1.group) } } }
    private func value(_ field: StereoscopySetting) -> String {
        values[field.id] ?? (perGame ? inherited[field.id] : nil) ?? field.fallback
    }
    private func enabled(_ field: StereoscopySetting) -> Bool {
        if field.id == "StereoMode" { return true }
        if (values["StereoMode"] ?? inherited["StereoMode"]) == "Off" { return false }
        if field.id == "StereoUiDetectThreshold" { return (values["StereoUiDetectMode"] ?? inherited["StereoUiDetectMode"]) != "0" }
        if field.id.hasPrefix("StereoPacked"), field.id != "StereoPackedEnable" {
            return !["false", "0", "no", "off"].contains((values["StereoPackedEnable"] ?? inherited["StereoPackedEnable"] ?? "true").lowercased())
        }
        return true
    }
    private func set(_ field: StereoscopySetting, _ value: String) {
        values[field.id] = value
        if field.id == "StereoPackedEnable", value == "true" {
            values["StereoFeedbackLoopFix"] = "0"
            values["StereoSbsRemapFix"] = "3"
        }
    }
    var body: some View {
        ForEach(groups, id: \.self) { group in
            Section(group) {
                ForEach(fields.filter { $0.group == group }) { field in
                    VStack(alignment: .leading, spacing: 6) {
                        control(field)
                        if !field.help.isEmpty {
                            Text(field.help).font(.caption).foregroundStyle(.secondary)
                        }
                        if perGame {
                            Button(values[field.id] == nil ? "Using Global Setting" : "Use Global Setting") { values.removeValue(forKey: field.id) }
                                .font(.caption).disabled(values[field.id] == nil)
                        } else {
                            Button("Reset to Default") { values[field.id] = field.fallback }
                                .font(.caption).disabled(value(field) == field.fallback)
                        }
                    }
                    .disabled(!enabled(field))
                }
                if group == "Depth" {
                    TextField("Convergence sequence", text: Binding(
                        get: { values["StereoConvergenceCycleValues"] ?? inherited["StereoConvergenceCycleValues"] ?? "10, 20, 30, 60, 120" },
                        set: { values["StereoConvergenceCycleValues"] = $0 }
                    ))
                    .disabled((values["StereoMode"] ?? inherited["StereoMode"]) == "Off")
                    if perGame {
                        Button("Use Global Convergence Sequence") { values.removeValue(forKey: "StereoConvergenceCycleValues") }
                    } else {
                        Button("Reset Convergence Sequence") { values["StereoConvergenceCycleValues"] = "10, 20, 30, 60, 120" }
                    }
                }
            }
        }
    }
    @ViewBuilder private func control(_ field: StereoscopySetting) -> some View {
        switch field.kind {
        case 0:
            Toggle(field.label, isOn: Binding(get: { ["true", "1"].contains(value(field)) }, set: { set(field, $0 ? "true" : "false") }))
        case 1:
            VStack(alignment: .leading) {
                HStack {
                    Text(field.label)
                    Spacer()
                    Text(value(field)).monospacedDigit()
                }
                Slider(value: Binding(get: { min(max(Double(value(field)) ?? field.minimum, field.minimum), field.maximum) },
                    set: { set(field, field.id == "StereoUiDetectThreshold" ? String(Int($0)) : String(format: "%.1f", $0)) }),
                    in: field.minimum...field.maximum, step: field.step)
                    .accessibilityLabel(field.label)
            }
        default:
            Picker(field.label, selection: Binding(get: { value(field) }, set: { set(field, $0) })) {
                ForEach(Array(field.choices.enumerated()), id: \.offset) { index, choice in
                    Text(choice).tag(field.kind == 3 ? choice : String(index))
                }
            }
        }
    }
}

struct StereoscopySettingsView: View {
    @State private var values: [String: String] = [:]
    @State private var loading = true
    var body: some View {
        Form {
            Text("3D rendering requires a hardware renderer. Software rendering stays in 2D.")
            StereoscopySettingsSections(values: $values)
        }
        .navigationTitle("Stereoscopic 3D")
        .onAppear(perform: reload)
        .onReceive(NotificationCenter.default.publisher(for: Notification.Name("ARMSX2StereoscopyChanged"))) { _ in reload() }
        .onChange(of: values) { old, new in
            guard !loading else { return }
            for (key, value) in new where old[key] != value {
                ARMSX2Bridge.setINIString("EmuCore/GS", key: key, value: value)
            }
            ARMSX2Bridge.applyGraphicsSettingsNow()
        }
    }
    private func reload() {
        loading = true
        values = ARMSX2Bridge.stereoscopyValues(forISO: nil, perGame: false)
        DispatchQueue.main.async { loading = false }
    }
}
