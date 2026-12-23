import QtQuick
import QtQuick.Dialogs
import QtQuick3D

// ファイルの保存・読込ダイアログ(デスクトップ版のみ)
Item {
    id: root
    property View3D view: null
    signal statusChanged(string message)
    property alias stlDialog: stlDialog
    property alias pngDialog: pngDialog
    property alias cfgSaveDialog: cfgSaveDialog
    property alias cfgLoadDialog: cfgLoadDialog

    FileDialog {
        id: stlDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["STL files (*.stl)"]
        defaultSuffix: "stl"
        onAccepted: root.statusChanged(sim.exportStl(selectedFile) ? "" : "STL の保存に失敗しました。");
    }

    FileDialog {
        id: pngDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["PNG files (*.png)"]
        defaultSuffix: "png"
        onAccepted: {
            var path = sim.urlToLocalFile(selectedFile);
            if (!path) {
                root.statusChanged("PNG の保存先パスが不正です。");
                return;
            }
            root.view.grabToImage(function(res) {
                if (!res || !res.saveToFile(path))
                    root.statusChanged("PNG の保存に失敗しました。");
                else
                    root.statusChanged("");
            });
        }
    }

    FileDialog {
        id: cfgSaveDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["JSON config (*.json)"]
        defaultSuffix: "json"
        onAccepted: root.statusChanged(sim.saveConfig(selectedFile) ? "" : "設定の保存に失敗しました。");
    }

    FileDialog {
        id: cfgLoadDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON config (*.json)"]
        onAccepted: root.statusChanged(sim.loadConfig(selectedFile) ? "" : "設定の読み込みに失敗しました。");
    }
}
