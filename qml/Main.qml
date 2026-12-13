import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick3D
import QtQuick3D.Helpers

ApplicationWindow {
    id: win
    width: 1320
    height: 860
    visible: true
    property bool mode3d: false
    // --- スクリーンショット用 ---
    property bool hidePanel: false      // CLI --shot 用にパネルとボタンを隠す
    property bool panelCollapsed: false // 狭い画面でのユーザー折りたたみ状態
    property real sceneTilt: 0          // 視点の傾き(度)
    property real camDistance: 650      // カメラ距離
    property string ioStatus: ""        // ファイル保存/読込エラー等の簡易通知
    title: mode3d ? "Snowflake 3D — " + sim3d.modelNames[sim3d.modelIndex]
                  : "Snowflake 3D — " + sim.modelNames[sim.modelIndex]

    function resetCamera() {
        originNode.position = Qt.vector3d(0, 0, 0);
        originNode.eulerRotation = Qt.vector3d(win.sceneTilt, 0, 0);
        camera.position = Qt.vector3d(0, 0, win.camDistance);
    }

    // ===== 3D ビュー =====
    View3D {
        id: view
        anchors.fill: parent

        environment: SceneEnvironment {
            backgroundMode: SceneEnvironment.Color
            clearColor: "#16263f"                       // 背景(深い青)
            lightProbe: Texture { source: "image://env/studio" } // IBL 反射
            probeExposure: 1.4
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
        }

        Node {
            id: originNode
            eulerRotation.x: win.sceneTilt
            PerspectiveCamera { id: camera; z: win.camDistance; clipFar: 20000; clipNear: 5 }
        }

        DirectionalLight { eulerRotation.x: -35; eulerRotation.y: -45; brightness: 1.3 }
        DirectionalLight { eulerRotation.x: 30; eulerRotation.y: 160; brightness: 0.6; color: "#bcd4ff" }
        DirectionalLight { eulerRotation.x: -88; brightness: 0.7 } // 上面を起こす光

        // 氷マテリアル(2D/3D 共有)
        PrincipledMaterial {
            id: iceMaterial
            baseColor: "#ffffff"   // インスタンス色で着色するため白
            metalness: 0.0
            roughness: 0.12
            specularAmount: 1.0
            clearcoatAmount: 1.0
            clearcoatRoughnessAmount: 0.10
            transmissionFactor: 0.55
            thicknessFactor: 6.0
            attenuationColor: "#bfe3ff"
            attenuationDistance: 90.0
            indexOfRefraction: 1.31
        }

        Model {              // 2D (高さフィールド、インスタンシング)
            visible: !win.mode3d
            geometry: hexPrism
            instancing: sim.instancing
            materials: iceMaterial
        }
        Model {              // 完全 3D (ボクセル、インスタンシング)
            visible: win.mode3d
            geometry: hexPrism
            instancing: sim3d.instancing
            materials: iceMaterial
        }

        OrbitCameraController { anchors.fill: parent; origin: originNode; camera: camera }
    }

    // 画面が狭いとパネルがビューをほぼ覆ってしまうので、折りたためるようにする。
    readonly property bool narrow: win.width < 900

    // ===== 操作パネル =====
    Frame {
        id: panelFrame
        visible: !win.hidePanel && !(win.narrow && win.panelCollapsed)
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 12
        // スマホ幅では画面からはみ出さないところまで縮める
        width: Math.min(340, win.width - 24)
        background: Rectangle { color: "#dd141a2b"; radius: 8 }
        clip: true

        // パネル上のドラッグ/ホイール操作が背後の OrbitCameraController へ透過するのを防ぐ
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: (wheel) => { wheel.accepted = true; }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            // 2D / 3D 切替 + 視点リセット
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Button {
                    Layout.fillWidth: true
                    text: win.mode3d ? "← 2D 表示へ戻る" : "完全 3D 表示へ →"
                    onClicked: {
                        win.mode3d = !win.mode3d;
                        if (win.mode3d) sim.stop(); else sim3d.stop();
                    }
                }
                Button {
                    text: "視点リセット"
                    onClicked: win.resetCamera()
                }
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    width: parent.width
                    spacing: 8

                    // ---------- 2D パネル ----------
                    ColumnLayout {
                        visible: !win.mode3d
                        Layout.fillWidth: true
                        spacing: 8

                        Label { text: "Step: " + sim.stepCount; color: "white"; font.pixelSize: 18; font.bold: true }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: "Growth: " + sim.growthPercent + "%"
                                  + (sim.atBoundary ? (sim.autoExpand && !sim.atCap ? "  — 格子を自動拡張中" : "  — 上限に到達(停止)") : "")
                            color: sim.atBoundary ? "#ffcf6b" : "#9fb3d1"; font.pixelSize: 12
                        }

                        Label { text: "Model"; color: "#9fb3d1"; font.pixelSize: 12 }
                        ComboBox {
                            id: modelBox2d
                            Layout.fillWidth: true
                            model: sim.modelNames
                            onActivated: sim.modelIndex = currentIndex
                            Binding { target: modelBox2d; property: "currentIndex"; value: sim.modelIndex }
                        }

                        // 初期条件(シード) + 自動拡張
                        Label { text: "Seed (初期条件)"; color: "#9fb3d1"; font.pixelSize: 12 }
                        ComboBox {
                            id: seedBox2d
                            Layout.fillWidth: true
                            model: sim.seedNames
                            onActivated: sim.seedType = currentIndex
                            Binding { target: seedBox2d; property: "currentIndex"; value: sim.seedType }
                        }
                        Label { text: "Seed size: " + sim.seedSize; color: "white"; font.pixelSize: 12 }
                        Slider {
                            id: seedSizeSlider2d
                            Layout.fillWidth: true
                            from: 1; to: 8; stepSize: 1; snapMode: Slider.SnapAlways
                            onMoved: sim.seedSize = Math.round(value)
                            Binding { target: seedSizeSlider2d; property: "value"; value: sim.seedSize }
                        }
                        Label { text: "Color"; color: "#9fb3d1"; font.pixelSize: 12 }
                        ComboBox {
                            id: colorBox2d
                            Layout.fillWidth: true
                            model: sim.colorModeNames
                            onActivated: sim.colorMode = currentIndex
                            Binding { target: colorBox2d; property: "currentIndex"; value: sim.colorMode }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { text: "格子を自動拡張"; color: "white"; font.pixelSize: 12; Layout.fillWidth: true }
                            Switch {
                                id: autoExpandSwitch2d
                                onToggled: sim.autoExpand = checked
                                Binding { target: autoExpandSwitch2d; property: "checked"; value: sim.autoExpand }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Button {
                                text: sim.running ? "|| Pause" : "▶ Play"
                                Layout.fillWidth: true
                                onClicked: sim.running ? sim.stop() : sim.start()
                            }
                            Button { text: "Step"; enabled: !sim.running; onClicked: sim.stepOnce() }
                            Button { text: "Reset"; onClicked: sim.reset() }
                        }

                        Label { text: "Presets"; color: "#9fb3d1"; font.pixelSize: 12 }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: sim.presetNames
                                Button { text: modelData; onClicked: sim.applyPreset(index) }
                            }
                        }

                        Label { text: "Parameters"; color: "#9fb3d1"; font.pixelSize: 12 }
                        Repeater {
                            model: sim.params
                            ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    text: modelData.name + ": " + Number(slider.value).toFixed(modelData.decimals)
                                          + (modelData.needsReset ? "  ※Reset" : "")
                                    color: "white"; font.pixelSize: 12
                                }
                                Slider {
                                    id: slider
                                    Layout.fillWidth: true
                                    from: modelData.min; to: modelData.max; value: modelData.value
                                    onMoved: sim.setParam(modelData.index, value)
                                }
                            }
                        }

                        Label { text: "Thickness (誇張): " + Number(sim.thickness).toFixed(1); color: "white"; font.pixelSize: 12 }
                        Slider {
                            id: thicknessSlider2d
                            Layout.fillWidth: true
                            from: 1.0; to: 20.0
                            onMoved: sim.thickness = value
                            Binding { target: thicknessSlider2d; property: "value"; value: sim.thickness }
                        }
                        Label { text: "Speed: " + sim.speed + " steps/tick"; color: "white"; font.pixelSize: 12 }
                        Slider {
                            id: speedSlider2d
                            Layout.fillWidth: true
                            from: 1; to: 20; stepSize: 1; snapMode: Slider.SnapAlways
                            onMoved: sim.speed = Math.round(value)
                            Binding { target: speedSlider2d; property: "value"; value: sim.speed }
                        }

                        RowLayout {
                            visible: !isWasm
                            Layout.fillWidth: true
                            Button { text: "Export STL"; Layout.fillWidth: true; onClicked: stlDialog.open() }
                            Button { text: "Save PNG"; Layout.fillWidth: true; onClicked: pngDialog.open() }
                        }
                        RowLayout {
                            visible: !isWasm
                            Layout.fillWidth: true
                            Button { text: "Save Config"; Layout.fillWidth: true; onClicked: cfgSaveDialog.open() }
                            Button { text: "Load Config"; Layout.fillWidth: true; onClicked: cfgLoadDialog.open() }
                        }
                    }

                    // ---------- 3D パネル ----------
                    ColumnLayout {
                        visible: win.mode3d
                        Layout.fillWidth: true
                        spacing: 8

                        Label { text: "Step: " + sim3d.stepCount; color: "white"; font.pixelSize: 18; font.bold: true }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: "Growth: " + sim3d.growthPercent + "%"
                                  + (sim3d.atBoundary ? (sim3d.autoExpand && !sim3d.atCap ? "  — 格子を自動拡張中" : "  — 上限に到達(停止)") : "")
                            color: sim3d.atBoundary ? "#ffcf6b" : "#9fb3d1"; font.pixelSize: 12
                        }
                        Label {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            text: "六角プリズム格子の 3 次元モデル。GG を選ぶと樹枝状に枝分かれします。"
                            color: "#9fb3d1"; font.pixelSize: 11
                        }

                        Label { text: "3D Model"; color: "#9fb3d1"; font.pixelSize: 12 }
                        ComboBox {
                            id: modelBox3d
                            Layout.fillWidth: true
                            model: sim3d.modelNames
                            onActivated: sim3d.modelIndex = currentIndex
                            Binding { target: modelBox3d; property: "currentIndex"; value: sim3d.modelIndex }
                        }

                        // 初期条件(シード) + 自動拡張
                        Label { text: "Seed (初期条件)"; color: "#9fb3d1"; font.pixelSize: 12 }
                        ComboBox {
                            id: seedBox3d
                            Layout.fillWidth: true
                            model: sim3d.seedNames
                            onActivated: sim3d.seedType = currentIndex
                            Binding { target: seedBox3d; property: "currentIndex"; value: sim3d.seedType }
                        }
                        Label { text: "Seed size: " + sim3d.seedSize; color: "white"; font.pixelSize: 12 }
                        Slider {
                            id: seedSizeSlider3d
                            Layout.fillWidth: true
                            from: 1; to: 8; stepSize: 1; snapMode: Slider.SnapAlways
                            onMoved: sim3d.seedSize = Math.round(value)
                            Binding { target: seedSizeSlider3d; property: "value"; value: sim3d.seedSize }
                        }
                        Label { text: "Color"; color: "#9fb3d1"; font.pixelSize: 12 }
                        ComboBox {
                            id: colorBox3d
                            Layout.fillWidth: true
                            model: sim3d.colorModeNames
                            onActivated: sim3d.colorMode = currentIndex
                            Binding { target: colorBox3d; property: "currentIndex"; value: sim3d.colorMode }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { text: "格子を自動拡張"; color: "white"; font.pixelSize: 12; Layout.fillWidth: true }
                            Switch {
                                id: autoExpandSwitch3d
                                onToggled: sim3d.autoExpand = checked
                                Binding { target: autoExpandSwitch3d; property: "checked"; value: sim3d.autoExpand }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Button {
                                text: sim3d.running ? "|| Pause" : "▶ Play"
                                Layout.fillWidth: true
                                onClicked: sim3d.running ? sim3d.stop() : sim3d.start()
                            }
                            Button { text: "Step"; enabled: !sim3d.running; onClicked: sim3d.stepOnce() }
                            Button { text: "Reset"; onClicked: sim3d.reset() }
                        }

                        Label { text: "Presets"; color: "#9fb3d1"; font.pixelSize: 12 }
                        Flow {
                            Layout.fillWidth: true; spacing: 6
                            Repeater {
                                model: sim3d.presetNames
                                Button { text: modelData; onClicked: sim3d.applyPreset(index) }
                            }
                        }

                        Label { text: "Parameters"; color: "#9fb3d1"; font.pixelSize: 12 }
                        Repeater {
                            model: sim3d.params
                            ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    text: modelData.name + ": " + Number(slider3.value).toFixed(modelData.decimals)
                                          + (modelData.needsReset ? "  ※Reset" : "")
                                    color: "white"; font.pixelSize: 12
                                }
                                Slider {
                                    id: slider3
                                    Layout.fillWidth: true
                                    from: modelData.min; to: modelData.max; value: modelData.value
                                    onMoved: sim3d.setParam(modelData.index, value)
                                }
                            }
                        }

                        Label { text: "Speed: " + sim3d.speed + " steps/tick"; color: "white"; font.pixelSize: 12 }
                        Slider {
                            id: speedSlider3d
                            Layout.fillWidth: true
                            from: 1; to: 10; stepSize: 1; snapMode: Slider.SnapAlways
                            onMoved: sim3d.speed = Math.round(value)
                            Binding { target: speedSlider3d; property: "value"; value: sim3d.speed }
                        }

                        Button {
                            visible: !isWasm
                            text: "Save PNG"
                            Layout.fillWidth: true
                            onClicked: pngDialog.open()
                        }
                    }
                }
            }

            Label {
                visible: win.ioStatus.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#ff9b8a"; font.pixelSize: 11
                text: win.ioStatus
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#9fb3d1"; font.pixelSize: 11
                text: "ドラッグ=回転 / ホイール=ズーム。"
            }
        }
    }

    FileDialog {
        id: stlDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["STL files (*.stl)"]
        defaultSuffix: "stl"
        onAccepted: win.ioStatus = sim.exportStl(selectedFile) ? "" : "STL の保存に失敗しました。"
    }

    // パネルの開閉ボタン（狭い画面のみ）
    RoundButton {
        visible: win.narrow && !win.hidePanel
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        z: 10
        width: 44
        height: 44
        text: win.panelCollapsed ? "≡" : "×"   // ≡ で開く / × で閉じる
        font.pixelSize: 18
        opacity: 0.9
        onClicked: win.panelCollapsed = !win.panelCollapsed
    }

    FileDialog {
        id: pngDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["PNG files (*.png)"]
        defaultSuffix: "png"
        onAccepted: {
            var path = sim.urlToLocalFile(selectedFile);
            if (!path) {
                win.ioStatus = "PNG の保存先パスが不正です。";
                return;
            }
            view.grabToImage(function(res) {
                if (!res || !res.saveToFile(path))
                    win.ioStatus = "PNG の保存に失敗しました。";
                else
                    win.ioStatus = "";
            });
        }
    }

    FileDialog {
        id: cfgSaveDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["JSON config (*.json)"]
        defaultSuffix: "json"
        onAccepted: win.ioStatus = sim.saveConfig(selectedFile) ? "" : "設定の保存に失敗しました。"
    }

    FileDialog {
        id: cfgLoadDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON config (*.json)"]
        onAccepted: win.ioStatus = sim.loadConfig(selectedFile) ? "" : "設定の読み込みに失敗しました。"
    }
}
