import QtQuick
import JES.Helpers

Item {
    property var wthr: ({})
    property var plr: ({})
    property var vol: ({})
    property var cal: ({})
    property var bat: ({})
    property var lbat: ({})
    property bool showConnect: false
    property string oldname: "null"
    property var audio: ({})
    property var network: ({})
    property var bluetooth: ({})
    

    JsonListen {
        command: localPath(Qt.resolvedUrl("scripts/vol.sh"))
        onDataChanged: {
            vol = data
        }
    }

    JsonListen {
        id: plrStream
        command: localPath(Qt.resolvedUrl("scripts/music"))
        debug: true
        onDataChanged: {
            plr = data
        }
    }

    JsonListen {
        id: calStream
        command: localPath(Qt.resolvedUrl("scripts/cal")) + " listen"
        onDataChanged: {
            cal = data
        }
    }

    JsonPoll {
        command: localPath(Qt.resolvedUrl("scripts/weather_wid.sh"))
        interval: 900000
        onDataChanged: {
            wthr = data
        }
    }

    JsonListen {
        command: localPath(Qt.resolvedUrl("scripts/phone.sh"))
        onDataChanged: {
            bat = data
            var nm = (bat && bat.name !== undefined && bat.name !== null) ? String(bat.name) : ""
            nm != oldname ? showConnect = true : showConnect = false
            oldname = nm
            connectTimer.restart()
        }
    }

    Timer {
        id: connectTimer
        interval: 2000
        onTriggered: vars.showConnect = false
    }
    
    JsonListen {
        id: lBatStream
        command: localPath(Qt.resolvedUrl("scripts/battery.sh"))
        onDataChanged: {
            lbat = data
        }
    }

    JsonListen {
        id: settingsAudio
        command: localPath(Qt.resolvedUrl("scripts/audio")) + " listen"
        onDataChanged: {
            audio = data
        }
    }
    
    JsonListen {
        id: settingsNetwork
        command: localPath(Qt.resolvedUrl("scripts/network")) + " listen"
        onDataChanged: {
            network = data
        }
    }
    
    JsonListen {
        id: settingsBluetooth
        command: localPath(Qt.resolvedUrl("scripts/bluetooth")) + " listen"
        onDataChanged: {
            bluetooth = data
        }
    }
}
