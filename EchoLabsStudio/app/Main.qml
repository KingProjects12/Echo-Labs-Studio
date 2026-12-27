pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import StudioView 1.0

ApplicationWindow {
    id: root
    width: Math.min(1370, Screen.desktopAvailableWidth * 0.95)
    height: Math.min(858, Screen.desktopAvailableHeight * 0.94)
    minimumWidth: 710
    minimumHeight: 535
    visible: true
    // Qt for Windows appends the display name to a document's title.
    title: d.loaded ? (Qt.platform.os === "windows" ? "" : "Echo Labs Studio   ·   ")
                      + d.title + (d.dirty ? " *" : "") : "Echo Labs Studio"
    color: "#0e1010"
    font.family: Qt.platform.os === "windows" ? "Segoe UI" : "DejaVu Sans"
    font.pixelSize: 13
    palette.window: "#151616"
    palette.button: "#202222"
    palette.text: "#e9e9e7"
    palette.windowText: "#e9e9e7"
    palette.buttonText: "#e9e9e7"
    palette.highlight: "#51493b"
    palette.highlightedText: "#eee7db"
    palette.base: "#181a1b"
    palette.placeholderText: "#898d8e"

    readonly property var d: studio.info
    readonly property var videoAccents: ({"coal":"#f2c683","graphite":"#76d8f9","wine":"#ff94af","violet":"#c3a0ff","blood":"#ff3155","lagoon":"#53f2cd","ember":"#ff9851","cobalt":"#829fff","rose":"#ff8dea","lime":"#c0ef54"})
    readonly property color videoAccent:videoAccents[d.style.palette]||"#f2c683"
    readonly property var videoBases: ({"coal":"#101113","graphite":"#18232f","wine":"#30111f","violet":"#211638","blood":"#12050d","lagoon":"#082729","ember":"#32190b","cobalt":"#0d1644","rose":"#341131","lime":"#1a250b"})
    readonly property color fg: "#e9e9e7"
    readonly property color dim: "#a3a6a5"
    readonly property color faint: "#868a89"
    readonly property color edge: "#292a2a"
    readonly property color card: "#181a1b"
    readonly property color accent: "#bca486"
    readonly property color valueInk: "#bda786"
    readonly property string workspaceLayout: studio.workspaceLayout
    readonly property bool compact: width < 1050
    readonly property bool shortWindow: height < 710
    property int sideTab: 0
    property bool bounds: false
    property bool quitOk: false
    property string pending: ""
    property string subs: ""
    property int editIndex: -1
    property int wordIndex: -1
    property string lastMessage: ""
    property bool errorMessage: false
    property string reason: ""
    property string resultInfo: ""
    property bool replaceLocked: false
    property bool afterSave: false
    property bool updateIslandActive: false
    property string updateIslandVersion: ""
    property string updateIslandText: ""
    property bool updateIslandError: false
    property bool updateIslandChecking: false
    property bool updateIslandInstalling: false
    readonly property bool updateIslandOffer: updateIslandVersion !== ""
    function showUpdateStatus(value,problem,finished) {
        updateIslandVersion=""
        updateIslandInstalling=false
        updateIslandText=value
        updateIslandError=problem
        updateIslandChecking=!finished
        updateIslandActive=true
        offerUpdate.stop()
        if(finished)offerUpdate.restart()
    }
    property bool controlsCollapsed: false
    property bool soundCollapsed: true
    readonly property int currentMs: d.start + studio.position
    readonly property int currentLine: {
        if(!d.loaded||currentMs>=d.end)return -1
        for(let i = d.lines.length - 1; i>=0; --i)
            if(d.lines[i].begin <= currentMs && d.lines[i].end > currentMs) return i
        return -1
    }

    function qaControl(name) {
        if(name==="templatePicker")return templatePicker
        if(name==="palettePicker")return palettePicker
        if(name==="discardButton")return discardButton
        if(name==="applyLine")return applyLine
        if(name==="importAtClip")return importAtClip
        if(name==="editSheet")return editSheet
        if(name==="cancelButton")return cancelButton
        if(name==="lineField")return lineText
        if(name==="fromField")return fromField
        if(name==="toField")return toField
        return null
    }
    function notify(value,problem) {
        lastMessage=value
        errorMessage=problem
        toast.open()
        hideToast.restart()
    }
    function openLocal(value) {
        if (studio.busy) return
        let name=String(value)
        if (/\.(srt|lrc)$/i.test(name)) {
            if(!d.loaded){notify("Choose an audio file first.",true);return}
            subs=name; replaceLocked=false; originSheet.open(); return
        }
        if (d.dirty) { pending=name; unsaved.open(); return }
        studio.openLocal(name)
    }
    function switchFile() {
        let target=pending
        pending=""
        if (target===":quit") {quitOk=true;close()}
        else if (target===":update") studio.installUpdate(updateSheet.releaseVersion)
        else if (target!=="") studio.openLocal(target)
    }
    function requestUpdate(version) {
        if(!version || version!==studio.updateAvailableVersion || studio.busy || studio.checkingUpdates)return
        root.updateIslandActive=false
        offerUpdate.stop()
        updateSheet.releaseVersion=version
        // The user explicitly clicked the update notice. Dirty/new projects get
        // a separate save confirmation rather than silently overwriting edits.
        if(d.loaded&&(!d.projectFile||d.dirty))updateSheet.open()
        else studio.installUpdate(version)
    }
    function saveFile(saveAs,next) {
        if(!d.loaded)return
        if (!saveAs && d.projectFile!=="") {
            if(studio.save() && next)switchFile()
        } else { afterSave=next;saveDialog.open() }
    }
    function updateClip() {
        studio.setClip(startField.text,lengthField.text,autoCheck.checked)
        startField.text=studio.time(d.start)
        lengthField.text=studio.time(d.duration)
    }
    function openEditor(i) {
        studio.pause()
        editIndex=i
        wordIndex=-1
        let t=currentMs
        if(i<0 && d.lines.length) t=Math.max(t,d.lines[d.lines.length-1].end)
        if(i<0 && t >= d.total) t=Math.min(currentMs,d.total-50)
        let row=i>=0?d.lines[i]:{text:"",begin:t,end:Math.min(t+2200,d.total)}
        lineText.text=row.text
        fromField.text=studio.time(row.begin)
        toField.text=studio.time(row.end)
        editSheet.open();lineText.forceActiveFocus()
    }
    function setWord(i) {
        wordIndex=i
        let row=d.lines[editIndex]
        let v=i>=0?row.words[i]:row
        lineText.text=v.text
        fromField.text=studio.time(v.begin)
        toField.text=studio.time(v.end)
    }
    function editApply() {
        let ok=wordIndex<0?studio.edit(editIndex,fromField.text,toField.text,lineText.text):
            studio.word(editIndex,wordIndex,fromField.text,toField.text,lineText.text)
        if(ok)editSheet.close()
    }
    function pasteOpen() {
        replaceLocked=false;pasteBox.clear();pasteSheet.open();pasteBox.forceActiveFocus()
    }
    function shortcutAllowed() {
        let f=activeFocusItem
        return !(f instanceof TextInput) && !(f instanceof TextEdit) && !studio.busy &&
            !updateSheet.visible&&!unsaved.visible&&!editSheet.visible&&!resultSheet.visible&&!options.visible&&!voiceSheet.visible&&
            !originSheet.visible&&!pasteSheet.visible&&!metadata.visible&&!relinkSheet.visible
    }
    onClosing: function(e) {
        if(quitOk)return
        if(studio.busy) {e.accepted=false;studio.cancel();return}
        if(d.dirty) { e.accepted=false;pending=":quit";unsaved.open() }
    }
    Shortcut { sequence:"Space";enabled:root.d.loaded && root.shortcutAllowed();onActivated:studio.toggle() }
    Shortcut { sequence:StandardKey.Open;enabled:!studio.busy;onActivated:openDialog.open() }
    Shortcut { sequence:StandardKey.Save;enabled:root.d.loaded&&!studio.busy;onActivated:root.saveFile(false,false) }
    Connections {
        target: studio
        function onChanged() {
            if(!startField.activeFocus)startField.text=studio.time(studio.info.start)
            if(!lengthField.activeFocus)lengthField.text=studio.time(studio.info.duration)
            autoCheck.checked=root.d.automatic
            wave.requestPaint()
        }
        function onMessage(text,error) {root.notify(text,error)}
        function onLoaded() {
            root.sideTab=0
            startField.text=studio.time(studio.info.start)
            lengthField.text=studio.time(studio.info.duration)
            autoCheck.checked=studio.info.automatic
            lyrics.positionViewAtBeginning()
            Qt.callLater(lyrics.followPlayhead)
        }
        function onUpdateAvailable(version){
            if(!version)return
            root.updateIslandVersion=version
            root.updateIslandText=""
            root.updateIslandError=false
            root.updateIslandChecking=false
            root.updateIslandActive=true
            offerUpdate.restart()
        }
        function onUpdateCheckStatus(text,problem,finished){root.showUpdateStatus(text,problem,finished)}
        function onUpdatesChanged(){
            if(root.updateIslandOffer&&!studio.updateAvailableVersion){root.updateIslandActive=false;offerUpdate.stop()}
        }
        function onFinished(details) {root.resultInfo=details;resultSheet.open()}
        function onNoVoice(message) {root.reason=message;voiceSheet.open()}
        function onNeedAudio(name) {root.reason=name;relinkSheet.open()}
        function onTaskChanged() {
            if(studio.installingUpdate){
                root.updateIslandInstalling=true
                root.updateIslandVersion=""
                root.updateIslandText=studio.status
                root.updateIslandError=false
                root.updateIslandChecking=false
                root.updateIslandActive=true
                offerUpdate.stop()
                workSheet.close()
            }else{
                if(root.updateIslandInstalling){root.updateIslandInstalling=false;root.updateIslandActive=false}
                if(studio.busy)workSheet.open()
                else workSheet.close()
            }
        }
        function onTick(){wave.requestPaint()}
    }

    component Txt: Text {
        color: root.fg
        font.family: root.font.family
        font.pixelSize: 13
        elide: Text.ElideRight
        textFormat: Text.PlainText
        verticalAlignment: Text.AlignVCenter
    }
    component Head: Txt {font.pixelSize:16;font.weight:Font.DemiBold}
    component Cap: Txt {color:root.dim;font.pixelSize:11;font.weight:Font.DemiBold;font.letterSpacing:1.2}
    component Notes: Txt {font.pixelSize:13;color:root.dim;wrapMode:Text.WordWrap;elide:Text.ElideNone;lineHeight:1.2;Layout.fillWidth:true}
    component CodeText: Txt {font.family:"DejaVu Sans Mono";font.pixelSize:12}
    component Pane: Rectangle {
        property bool previewPanel:false
        radius:12; border.width:1; border.color:previewPanel?"#292a29":root.edge
        gradient:Gradient{
            GradientStop{position:0;color:previewPanel?"#1b1c1b":"#1a1b1b"}
            GradientStop{position:.74;color:previewPanel?"#131414":"#141515"}
            GradientStop{position:1;color:"#131414"}
        }
        Rectangle{
            anchors.top:parent.top;anchors.topMargin:1;anchors.horizontalCenter:parent.horizontalCenter
            height:1;width:Math.max(0,parent.width-24);color:"#09ffffff"
        }
    }
    // A background, never a second set of controls.
    component Inset: Rectangle {
        required property Item first
        required property Item last
        x:0;y:first.y-8;width:styleList.width;height:Math.max(0,last.y+last.height-y+8)
        radius:9
        gradient:Gradient{
            GradientStop{position:0;color:"#141515"}
            GradientStop{position:1;color:"#101111"}
        }
        border.color:"#202121"
    }
    component Soft: ColorAnimation {duration:115;easing.type:Easing.OutQuad}
    component Ease: NumberAnimation {duration:130;easing.type:Easing.OutCubic}
    component Divider: Rectangle {color:root.edge;implicitHeight:1;Layout.fillWidth:true}
    component Glyph: Canvas {
        id: symbol
        property string icon:""
        property color ink:root.fg
        implicitWidth:18;implicitHeight:18
        onIconChanged:requestPaint()
        onInkChanged:requestPaint()
        onPaint:{
            let c=getContext("2d");c.reset()
            c.scale(width/24,height/24);c.strokeStyle=ink;c.fillStyle=ink
            c.lineWidth=1.8;c.lineJoin="round";c.lineCap="round"
            function line(a,fill) {c.beginPath();c.moveTo(a[0],a[1]);for(let i=2;i<a.length;i+=2)c.lineTo(a[i],a[i+1]);if(fill)c.fill();else c.stroke()}
            function circle(x,y,r){c.beginPath();c.arc(x,y,r,0,Math.PI*2);c.stroke()}
            switch(icon){
            case "folder":line([2,19,2,5,9,5,11,8,21,8,21,11]);line([2,19,5,11,23,11,20,19,2,19]);break
            case "save":line([4,3,16,3,21,8,21,21,4,21,4,3]);line([8,3,8,9,16,9,16,3]);line([8,20,8,14,17,14,17,20]);break
            case "music":line([9,17,9,6,20,3,20,15]);circle(5.5,17.5,3.2);circle(16.5,15.5,3.2);break
            case "vinyl":circle(12,12,10);circle(12,12,7);circle(12,12,3.3);circle(12,12,.8);break
            case "film":line([3,5,15,5,15,19,3,19,3,5]);line([15,10,21,7,21,17,15,14]);break
            case "edit":line([4,16,16,4,20,8,8,20,3,21,4,16]);line([13,7,17,11]);break
            case "up":line([6,15,12,9,18,15]);break
            case "down":line([6,9,12,15,18,9]);break
            case "arrow":line([4,12,20,12]);line([14,6,20,12,14,18]);break
            case "start":line([5,5,5,19]);line([19,5,8,12,19,19,19,5],true);break
            case "play":line([6,3,21,12,6,21,6,3],true);break
            case "pause":c.fillRect(5,4,5,16);c.fillRect(14,4,5,16);break
            case "plus":line([5,12,19,12]);line([12,5,12,19]);break
            case "mark":circle(12,12,8);line([12,7,12,12,16,14]);break
            case "bounds":line([8,4,4,4,4,8]);line([16,4,20,4,20,8]);line([8,20,4,20,4,16]);line([16,20,20,20,20,16]);break
            case "lock":line([5,11,19,11,19,21,5,21,5,11]);line([8,11,8,6,10,4,14,4,16,6,16,11]);break
            case "check":line([4,12,10,18,20,6]);break
            case "reset":c.beginPath();c.arc(12,12,8,-2.4,2.65);c.stroke();line([4,3,4,10,11,10]);break
            case "warning":line([12,2,23,21,1,21,12,2]);line([12,9,12,14]);c.fillRect(11,16.5,2,2);break
            case "settings":
                c.beginPath()
                for(let tooth=0;tooth<8;++tooth)for(let step=0;step<4;++step){
                    let a=(tooth+(step-.5)*.25)*Math.PI/4
                    let r=step<2?10.25:7.8
                    let xx=12+r*Math.cos(a),yy=12+r*Math.sin(a)
                    if(!tooth&&!step)c.moveTo(xx,yy);else c.lineTo(xx,yy)
                }
                c.closePath();c.stroke();circle(12,12,3.1);break
            case "dots":for(let x of [5,12,19]){c.beginPath();c.arc(x,12,1.7,0,6.29);c.fill()}break
            case "close":line([6,6,18,18]);line([18,6,6,18]);break
            case "file":line([5,3,15,3,20,8,20,21,5,21,5,3]);line([14,3,14,9,20,9]);line([9,13,16,13]);line([9,17,14,17]);break
            case "wave":for(let j=0;j<5;++j){let t=[3,6,10,5,3][j];line([3+4.5*j,12-t,3+4.5*j,12+t])}break
            case "spark":line([10,3,12.6,10.4,20,13,12.6,15.6,10,23,7.4,15.6,0,13,7.4,10.4,10,3],true);line([19,1,19,7]);line([16,4,22,4]);break
            }
        }
    }
    component Btn: Button {
        id: b
        property bool primary:false
        property bool flatLook:false
        property bool selected:false
        property string glyph:""
        property string hint:""
        property color ink:primary?"#c6af8a":selected?root.valueInk:root.fg
        Accessible.name:text!==""?text:hint
        scale:down?0.974:1
        Behavior on scale { Ease {duration:84} }
        Behavior on opacity {Ease {}}
        padding:10;leftPadding:text?13:8;rightPadding:leftPadding
        implicitHeight:38
        implicitWidth: Math.max(34,btnContent.implicitWidth+leftPadding+rightPadding)
        opacity:enabled?1:.38
        hoverEnabled:true
        font.pixelSize:13
        focusPolicy: Qt.TabFocus
        background:Rectangle{
            radius:9
            id:buttonSurface
            property color surface: b.primary?(b.down?"#2f2a22":b.hovered?"#454036":"#3e3a32"):
                b.selected?"#322f29":b.down?"#232525":b.hovered?"#242626":b.flatLook?"transparent":"#191b1d"
            property color shade:b.primary?(b.hovered?"#3d372e":"#302d27"):
                b.selected?"#282722":b.hovered?"#1b1d1e":b.flatLook?"transparent":"#141618"
            Behavior on surface { Soft{} }
            Behavior on shade { Soft{} }
            gradient:Gradient{
                GradientStop{position:0;color:buttonSurface.surface}
                GradientStop{position:1;color:buttonSurface.shade}
            }
            border.color:b.visualFocus?root.accent:b.primary||b.selected?(b.hovered?"#746950":"#51493b"):
                         b.flatLook?"transparent":b.hovered?"#424441":"#2e3033"
            Behavior on border.color {Soft{}}
        }
        contentItem:Item{
            id:btnContent
            implicitWidth:btnRow.implicitWidth
            implicitHeight:btnRow.implicitHeight
            Row{
                id:btnRow;anchors.centerIn:parent;spacing:7
                Glyph{visible:b.glyph!=="";icon:b.glyph;ink:b.ink;width:17;height:17;anchors.verticalCenter:parent.verticalCenter}
                Txt{visible:b.text!=="";text:b.text;color:b.ink;font.pixelSize:b.font.pixelSize;font.weight:b.primary?Font.DemiBold:Font.Medium;anchors.verticalCenter:parent.verticalCenter}
            }
        }
        ToolTip.visible:hovered && hint!==""
        ToolTip.text:hint
        ToolTip.delay:480
        HoverHandler {cursorShape:Qt.PointingHandCursor}
    }
    component Input: TextField {
        id:box
        implicitHeight:38
        implicitWidth:128
        selectByMouse:true
        color:root.fg
        selectionColor:"#5b5242"
        placeholderTextColor:root.faint
        font.pixelSize:13
        padding:10
        background:Rectangle {color:"#101112";border.color:box.activeFocus?root.accent:"#30312f";radius:8;Behavior on border.color {Soft{}}}
        Keys.onEscapePressed:focus=false
    }
    component ClockInput: Input {
        font.family:"DejaVu Sans Mono";font.pixelSize:13;horizontalAlignment:TextInput.AlignHCenter
        inputMethodHints:Qt.ImhFormattedNumbersOnly
        maximumLength:14;topPadding:4;bottomPadding:4
    }
    component Check: CheckBox {
        id:check
        padding:0;spacing:8
        implicitHeight:24
        indicator:Rectangle {
            anchors.verticalCenter:parent.verticalCenter
            width:16;height:16;radius:5
            border.color:check.checked?root.accent:"#464846"
            color:check.checked?root.accent:root.card
            Behavior on border.color {Soft{}}
            Behavior on color {Soft{}}
            Glyph{
                anchors.fill:parent;anchors.margins:1;opacity:check.checked?1:0;scale:check.checked?1:.65
                icon:"check";ink:"#151513"
                Behavior on opacity {Ease{}} Behavior on scale {Ease{}}
            }
        }
        contentItem:Txt {leftPadding:24;text:check.text;color:check.enabled?root.dim:root.faint;font.pixelSize:12}
    }
    component Sheet: Popup {
        property int size:436
        anchors.centerIn:Overlay.overlay
        width:Math.min(size,root.width-44)
        padding:23
        modal:true;focus:true
        closePolicy:Popup.CloseOnEscape
        background:Rectangle{
            radius:18;border.color:"#373936"
            gradient:Gradient{GradientStop{position:0;color:"#252624"}GradientStop{position:1;color:"#191a19"}}
            Rectangle{anchors.fill:parent;anchors.margins:1;radius:17;border.color:"#0affffff";color:"transparent"}
        }
        enter:Transition{
            NumberAnimation{property:"opacity";from:0;to:1;duration:115}
            NumberAnimation{property:"scale";from:.984;to:1;duration:132;easing.type:Easing.OutCubic}
        }
        exit:Transition{NumberAnimation{property:"opacity";to:0;duration:88}}
        Overlay.modal: Rectangle {color:"#ad050606"}
    }
    component SheetTitle: RowLayout {
        property string title:""
        property var sheet
        Layout.fillWidth:true
        Head{text:parent.title;font.pixelSize:18;Layout.fillWidth:true}
        Btn{glyph:"close";flatLook:true;implicitHeight:30;onClicked:parent.sheet.close();hint:"Close"}
    }

    component Meter: ColumnLayout {
        id:meter
        property string label
        property string key
        property int lower:0
        property int upper:100
        property string units:"%"
        readonly property int reading: key==="outputGainDb"?root.d.outputGainDb:key==="previewVolume"?studio.previewVolume:root.d.style[key]
        Layout.fillWidth:true
        spacing:3
        RowLayout{
            Layout.fillWidth:true
            Txt{text:meter.label;Layout.fillWidth:true;font.pixelSize:13}
            CodeText{text:String(meter.reading).replace("-","−")+meter.units;color:root.valueInk}
        }
        Slider{
            id:s
            Accessible.name:meter.label
            hoverEnabled:true
            property real eased:visualPosition
            Behavior on eased {enabled:!s.pressed;Ease{duration:95}}
            from:meter.lower;to:meter.upper;stepSize:1
            objectName:meter.key+"Slider"
            value:meter.reading
            Layout.fillWidth:true;implicitHeight:24
            leftPadding:0;rightPadding:0
            onMoved:{
                if(meter.key==="outputGainDb")studio.setOutputGain(Math.round(value))
                else if(meter.key==="previewVolume")studio.setPreviewVolume(Math.round(value))
                else studio.style(meter.key,Math.round(value))
            }
            background:Rectangle{
                x:s.leftPadding;y:s.topPadding+s.availableHeight/2-height/2
                width:s.availableWidth;height:4;radius:2;color:"#323331"
                Rectangle{width:parent.width*s.eased;height:4;radius:2;color:root.accent}
            }
            handle:Rectangle {
                x:s.leftPadding+s.eased*(s.availableWidth-width)
                y:s.topPadding+s.availableHeight/2-height/2
                width:14;height:14;radius:7
                color:s.pressed?"#d7c6a4":"#c6b28e"
                border.color:s.hovered?"#ddc9a7":"#d0bea0"
                scale:s.pressed?1.16:s.hovered?1.08:1
                Behavior on scale {Ease{duration:92}}
                Behavior on color {Soft{}}
            }
        }
    }
    component LookPicker: ComboBox {
        id:pick
        required property string field
        required property var ids
        required property var labels
        readonly property bool swatch: field==="palette"
        model:labels
        currentIndex:Math.max(0,ids.indexOf(root.d.style[field]))
        onActivated:function(i){if(i>=0&&i<ids.length)studio.setLook(field,ids[i])}
        implicitHeight:34
        Layout.fillWidth:true
        Layout.minimumWidth:120
        leftPadding:11;rightPadding:25;topPadding:0;bottomPadding:0
        background:Rectangle{
            color:pick.hovered?"#242626":root.card;radius:8
            border.color:pick.visualFocus||pick.popup.visible?root.accent:"#303230"
        }
        indicator:Glyph{icon:"down";width:14;height:14;ink:root.dim;anchors.verticalCenter:parent.verticalCenter;anchors.right:parent.right;anchors.rightMargin:8}
        contentItem:RowLayout{
            spacing:8
            Rectangle{
                visible:pick.swatch;implicitWidth:15;implicitHeight:15;radius:5
                color:root.videoAccent
            }
            Txt{Layout.fillWidth:true;Layout.minimumWidth:0;text:pick.displayText;font.pixelSize:13;fontSizeMode:Text.HorizontalFit;minimumPixelSize:11;elide:Text.ElideNone}
        }
        delegate:ItemDelegate{
            id:entry
            required property int index
            required property string modelData
            width:pick.width-2;height:36
            leftPadding:10;rightPadding:10
            highlighted:pick.highlightedIndex===index
            background:Rectangle{color:entry.highlighted?"#36332d":"#151718";radius:6}
            contentItem:RowLayout{
                spacing:8
                Rectangle{
                    visible:pick.swatch;implicitWidth:15;implicitHeight:15;radius:5
                    color:pick.swatch?root.videoAccents[pick.ids[entry.index]]:root.accent
                }
                Txt{Layout.fillWidth:true;Layout.minimumWidth:0;text:entry.modelData;font.pixelSize:13;fontSizeMode:Text.HorizontalFit;minimumPixelSize:11;elide:Text.ElideNone}
                Glyph{visible:entry.index===pick.currentIndex;icon:"check";ink:root.valueInk;width:15;height:15}
            }
        }
        popup:Popup{
            y:pick.height+3;width:pick.width
            implicitHeight:Math.min(contentItem.implicitHeight+2,root.height-40)
            padding:1;topMargin:6;bottomMargin:6
            contentItem:ListView{
                clip:true;implicitHeight:contentHeight
                model:pick.popup.visible?pick.delegateModel:null
                currentIndex:pick.highlightedIndex
            }
            background:Rectangle{color:"#151718";border.color:"#3a3b38";radius:8}
        }
    }
    component LanguageMenu: ComboBox {
        id:lang
        readonly property var codes:["auto","ru","en","es","de","fr","it","pt","uk","ja","ko","zh"]
        model:["Auto","Russian","English","Spanish","German","French","Italian","Portuguese","Ukrainian","Japanese","Korean","Chinese"]
        currentIndex:Math.max(0,codes.indexOf(root.d.language))
        onActivated:function(i){studio.setLanguage(codes[i])}
        implicitHeight:32;implicitWidth:104
        contentItem:Txt {text:lang.displayText;leftPadding:7;rightPadding:12;font.pixelSize:12}
        background:Rectangle{color:root.card;radius:8;border.color:lang.activeFocus?root.accent:"#30312f"}
        indicator:Glyph{icon:"down";width:14;height:14;ink:root.dim;anchors.right:parent.right;anchors.verticalCenter:parent.verticalCenter;anchors.rightMargin:7}
        delegate:ItemDelegate {
            required property int index
            required property string modelData
            width:lang.width;height:32
            highlighted:lang.highlightedIndex===index
            contentItem:Txt{text:modelData;font.pixelSize:12}
            background:Rectangle{color:parent.highlighted?"#36332d":"#17191a"}
        }
    }

    ColumnLayout {
        anchors.fill:parent;spacing:0
        Rectangle{
            Layout.fillWidth:true
            Layout.preferredHeight:root.shortWindow?60:72
            gradient:Gradient{GradientStop{position:0;color:"#1a1b1b"}GradientStop{position:1;color:"#141515"}}
            Rectangle{anchors.bottom:parent.bottom;width:parent.width;height:1;color:root.edge}
            RowLayout{
                anchors.fill:parent;anchors.leftMargin:root.compact?14:22;anchors.rightMargin:anchors.leftMargin;spacing:10
                Image{source:"qrc:/assets/studio.png";sourceSize.width:80;sourceSize.height:80;Layout.preferredWidth:36;Layout.preferredHeight:36;Layout.maximumHeight:36;Layout.maximumWidth:36;smooth:true}
                Head{text:"Echo Labs Studio";font.pixelSize:root.compact?14:18;font.letterSpacing:-.5;Layout.rightMargin:root.compact?0:8}
                Rectangle{implicitWidth:1;implicitHeight:25;color:"#2b2d2c";visible:!root.compact}
                Btn{objectName:"projectButton";enabled:!root.updateIslandInstalling;glyph:"folder";text:root.compact?"":"Project";hint:"Open a project or track  ·  Ctrl+O";flatLook:true;onClicked:openDialog.open()}
                Btn{
                    objectName:"saveProjectButton";glyph:"save";text:root.compact?"":"Save project"
                    hint:"Save project  ·  Ctrl+S";enabled:root.d.loaded&&!studio.busy
                    onClicked:root.saveFile(false,false)
                }
                Item{Layout.fillWidth:true;Layout.minimumWidth:0;Layout.preferredWidth:70}
                Item{
                    visible:root.d.loaded||root.updateIslandActive||updateIsland.opacity>.01
                    objectName:"trackTitleSlot"
                    Layout.fillWidth:true;Layout.preferredWidth:330;Layout.maximumWidth:390;Layout.minimumWidth:0
                    implicitHeight:44
                    Rectangle{
                        objectName:"projectTitle";anchors.fill:parent;anchors.topMargin:2;anchors.bottomMargin:2
                        opacity:root.d.loaded&&!root.updateIslandActive?1:0;visible:opacity>.01;enabled:!root.updateIslandActive
                        radius:9;color:metadataArea.containsMouse?"#242626":"#181a1b";clip:true
                        Behavior on opacity{NumberAnimation{duration:180;easing.type:Easing.OutCubic}}
                        RowLayout{
                            anchors.fill:parent;anchors.leftMargin:11;anchors.rightMargin:11;spacing:10
                            Glyph{icon:"music";ink:root.valueInk;implicitWidth:16;implicitHeight:16}
                            Txt{text:root.d.title+(root.d.artist!==""?"  ·  "+root.d.artist:"");Layout.fillWidth:true;Layout.minimumWidth:0;horizontalAlignment:Text.AlignHCenter}
                            Glyph{icon:"edit";ink:root.dim;implicitWidth:14;implicitHeight:14}
                        }
                        MouseArea{id:metadataArea;anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.PointingHandCursor;onClicked:{nameField.text=root.d.title;artistField.text=root.d.artist;metadata.open()}}
                    }
                    Rectangle{
                        id:updateIsland;objectName:"updateIsland";anchors.centerIn:parent;width:Math.min(parent.width,root.updateIslandActive?344:220);height:parent.height
                        opacity:root.updateIslandActive?1:0;visible:opacity>.01;enabled:root.updateIslandActive
                        scale:root.updateIslandActive?1:.92;radius:22;clip:true
                        color:"#0b0c0d";border.color:root.updateIslandError?"#79554d":"#665743"
                        Behavior on width{NumberAnimation{duration:280;easing.type:Easing.OutCubic}}
                        Behavior on opacity{NumberAnimation{duration:210;easing.type:Easing.OutCubic}}
                        Behavior on scale{NumberAnimation{duration:240;easing.type:Easing.OutBack}}
                        RowLayout{
                            anchors.fill:parent;anchors.leftMargin:10;anchors.rightMargin:5;spacing:4
                            Button{
                                id:updateIslandOpen;objectName:"updateIslandOpen";Layout.fillWidth:true;Layout.minimumWidth:0;Layout.fillHeight:true
                                padding:0;hoverEnabled:true;enabled:!root.updateIslandOffer||(!studio.busy&&!studio.checkingUpdates)
                                Accessible.name:root.updateIslandOffer?"Install Echo Labs Studio "+root.updateIslandVersion:root.updateIslandText
                                background:Rectangle{color:root.updateIslandOffer&&updateIslandOpen.hovered?"#1b1b19":"transparent";radius:18}
                                contentItem:RowLayout{
                                    spacing:9
                                    Rectangle{
                                        Layout.preferredWidth:32;Layout.preferredHeight:32;radius:16
                                        color:"#24211d";border.color:"#514537"
                                        Canvas{
                                            id:recordProgress
                                            objectName:"updateVinylProgress"
                                            anchors.fill:parent
                                            visible:root.updateIslandInstalling
                                            property real fraction:studio.progress/100
                                            Behavior on fraction{NumberAnimation{duration:160;easing.type:Easing.OutCubic}}
                                            onFractionChanged:requestPaint()
                                            onVisibleChanged:requestPaint()
                                            onPaint:{
                                                let c=getContext("2d");c.reset()
                                                if(fraction<=0)return
                                                c.beginPath();c.moveTo(width/2,height/2)
                                                c.arc(width/2,height/2,width/2-2,-Math.PI/2,-Math.PI/2+fraction*2*Math.PI,false)
                                                c.closePath();c.fillStyle="#a18b64";c.fill()
                                            }
                                        }
                                        Glyph{
                                            anchors.centerIn:parent;icon:"vinyl";ink:root.updateIslandInstalling?"#eadeca":root.valueInk;width:24;height:24
                                            RotationAnimator on rotation{from:0;to:360;duration:1800;loops:Animation.Infinite;running:root.updateIslandActive&&root.updateIslandChecking}
                                        }
                                    }
                                    ColumnLayout{
                                        spacing:0;Layout.fillWidth:true;Layout.minimumWidth:0
                                        Txt{
                                            objectName:"updateIslandHeading"
                                            text:root.updateIslandInstalling?"Installing update  ·  "+studio.progress+"%":root.updateIslandOffer?"New version available":root.updateIslandChecking?"Checking for updates":root.updateIslandError?"Update check failed":"Update check complete"
                                            color:root.fg;font.pixelSize:12;font.weight:Font.Medium;Layout.fillWidth:true
                                        }
                                        Txt{
                                            objectName:"updateIslandDetail"
                                            text:root.updateIslandOffer?"Echo Labs Studio "+root.updateIslandVersion:root.updateIslandChecking?"GitHub Releases":root.updateIslandText
                                            color:root.updateIslandError?"#e89784":root.valueInk;font.pixelSize:11;Layout.fillWidth:true
                                        }
                                    }
                                }
                                ToolTip.visible:hovered;ToolTip.text:root.updateIslandOffer?"Download, verify and install this update":root.updateIslandText;ToolTip.delay:350
                                onClicked:if(root.updateIslandOffer)root.requestUpdate(root.updateIslandVersion)
                                HoverHandler{cursorShape:root.updateIslandOffer?Qt.PointingHandCursor:Qt.ArrowCursor}
                            }
                            Btn{objectName:"updateIslandDismiss";glyph:"close";hint:root.updateIslandInstalling?"Cancel update":"Dismiss update notice";flatLook:true;Layout.preferredWidth:30;implicitWidth:30;implicitHeight:30
                                enabled:!root.updateIslandInstalling||studio.progress<100
                                onClicked:{if(root.updateIslandInstalling)studio.cancel();else{root.updateIslandActive=false;offerUpdate.stop()}}}
                        }
                    }
                }
                Item{Layout.fillWidth:true;Layout.minimumWidth:0;Layout.preferredWidth:70}
                Btn{objectName:"newTrackButton";enabled:!root.updateIslandInstalling;glyph:"plus";text:"New track";onClicked:trackDialog.open()}
                Btn{
                    objectName:"createButton";enabled:!root.updateIslandInstalling;primary:true;glyph:"spark";text:"Create"
                    Layout.preferredWidth:root.compact?115:139
                    implicitHeight:40
                    onClicked:{if(!root.d.loaded)trackDialog.open();else {root.contentItem.forceActiveFocus();studio.create()}}
                }
                Btn{objectName:"settingsButton";enabled:!root.updateIslandInstalling;glyph:"settings";flatLook:true;hint:"Settings";onClicked:options.open()}
            }
        }
        RowLayout{
            enabled:!root.updateIslandInstalling
            Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:0
            Layout.margins:root.shortWindow?10:16;spacing:root.shortWindow?10:14
            ColumnLayout{
                Layout.preferredWidth:root.compact?306:Math.min(376,Math.max(320,root.width*.266))
                Layout.maximumWidth:root.compact?306:Math.min(376,Math.max(320,root.width*.266))
                Layout.minimumWidth:296
                Layout.fillHeight:true;Layout.minimumHeight:0;spacing:10
                RowLayout{
                    visible:root.compact;Layout.fillWidth:true;spacing:5
                    Btn{text:"Lyrics";glyph:"file";selected:root.sideTab===0;onClicked:root.sideTab=0;Layout.fillWidth:true;implicitHeight:32}
                    Btn{text:"Appearance";glyph:"wave";selected:root.sideTab===1;onClicked:root.sideTab=1;Layout.fillWidth:true;implicitHeight:32}
                }
                Item{
                    id:leftHost
                    Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:0
                    ColumnLayout{
                        visible:!root.compact||root.sideTab===0
                        anchors.fill:parent;spacing:12
                        Pane{
                            Layout.fillWidth:true
                            implicitHeight:root.shortWindow?119:154
                            ColumnLayout{
                                anchors.fill:parent;anchors.margins:root.shortWindow?11:16
                                spacing:root.shortWindow?4:9
                                RowLayout{
                                    Layout.fillWidth:true
                                    Head{text:"Clip";Layout.fillWidth:true}
                                    CodeText{color:root.dim;text:root.d.loaded?studio.time(root.d.total,false):"—:—"}
                                }
                                RowLayout{
                                    Layout.fillWidth:true;spacing:10
                                    ColumnLayout{
                                        spacing:4
                                        Txt{text:"Start";font.pixelSize:12;color:root.dim}
                                        ClockInput{
                                            id:startField;objectName:"startField";Layout.fillWidth:true;Layout.minimumWidth:0
                                            enabled:root.d.loaded
                                            text:"00:00.000";implicitHeight:root.shortWindow?30:37
                                            onTextEdited:autoCheck.checked=false
                                            onEditingFinished:if(root.d.loaded&&text!==studio.time(root.d.start))root.updateClip()
                                            onAccepted:focus=false
                                        }
                                    }
                                    ColumnLayout{
                                        spacing:4
                                        Txt{text:"Duration";font.pixelSize:12;color:root.dim}
                                        ClockInput{
                                            id:lengthField;objectName:"lengthField";Layout.fillWidth:true;Layout.minimumWidth:0
                                            enabled:root.d.loaded
                                            text:"00:00.000";implicitHeight:root.shortWindow?30:37
                                            onEditingFinished:if(root.d.loaded&&text!==studio.time(root.d.duration))root.updateClip()
                                            onAccepted:focus=false
                                        }
                                    }
                                }
                                Check{
                                    id:autoCheck;objectName:"autoCheck";text:"Start 0.5 s before vocals";checked:false
                                    enabled:root.d.loaded
                                    onToggled:root.updateClip()
                                }
                            }
                        }
                        Pane{
                            Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:90;clip:true
                            ColumnLayout{
                                anchors.fill:parent;anchors.margins:root.shortWindow?11:16;spacing:root.shortWindow?6:11
                                RowLayout{
                                    Layout.fillWidth:true
                                    Head{text:"Lyrics";Layout.fillWidth:true}
                                    Txt{visible:root.d.detected!=="";color:root.valueInk;text:root.d.detected.toUpperCase();font.pixelSize:11}
                                    LanguageMenu{}
                                }
                                RowLayout{
                                    Layout.fillWidth:true;spacing:7
                                    Btn{text:"Transcribe";glyph:"wave";Layout.fillWidth:true;implicitHeight:33;enabled:root.d.loaded;onClicked:studio.transcribe();hint:"Transcribe again and keep locked lines"}
                                    Btn{text:"No lyrics";selected:root.d.visual;implicitHeight:33;enabled:root.d.loaded;onClicked:studio.visual(!root.d.visual);hint:"Create a visualizer and keep the lyrics in the project"}
                                }
                                Divider{}
                                Item{
                                    Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:0;clip:true
                                    Column{
                                        visible:root.d.lines.length===0
                                        anchors.centerIn:parent;width:parent.width-8;spacing:9
                                        Glyph{visible:parent.parent.height>112;icon:root.d.visual?"wave":"file";width:29;height:29;ink:root.faint;anchors.horizontalCenter:parent.horizontalCenter}
                                        Txt{
                                            text:root.d.visual?"Visualizer":root.d.loaded?"Lyrics will appear here":"No lines yet"
                                            width:parent.width;horizontalAlignment:Text.AlignHCenter;font.weight:Font.Medium
                                        }
                                        Txt{
                                            text:root.d.visual?"The clip will contain music and a waveform.":root.d.loaded?"Click Create to transcribe, or add lyrics manually.":"Choose a track or drop it onto the preview."
                                            wrapMode:Text.WordWrap;elide:Text.ElideNone
                                            lineHeight:1.23;width:parent.width;color:root.dim;font.pixelSize:12
                                            horizontalAlignment:Text.AlignHCenter
                                        }
                                    }
                                    ListView{
                                        id:lyrics;anchors.fill:parent;clip:true;spacing:5
                                        opacity:root.d.visual ? 0.43 : 1
                                        model:root.d.lines
                                        boundsBehavior:Flickable.StopAtBounds
                                        ScrollBar.vertical:ScrollBar{}
                                        objectName:"lyricList"
                                        function followPlayhead(){
                                            if(root.currentLine>=0 && root.currentLine<count)
                                                positionViewAtIndex(root.currentLine,ListView.Contain)
                                        }
                                        Connections {
                                            target:root
                                            function onCurrentLineChanged(){Qt.callLater(lyrics.followPlayhead)}
                                        }
                                        onModelChanged:Qt.callLater(lyrics.followPlayhead)
                                        delegate:Rectangle{
                                            id:row
                                            required property int index
                                            required property var modelData
                                            readonly property bool highlighted:root.currentLine===index
                                            objectName:"lyricRow"+index
                                            width:lyrics.width-5;height:root.shortWindow?47:52;radius:9
                                            color:!highlighted&&rowMouse.containsMouse?"#131515":"#101112"
                                            border.color:highlighted?"#bda786":rowMouse.containsMouse?"#3b3a36":"#1d1e1e"
                                            border.width:1
                                            Behavior on color {Soft{}}
                                            Behavior on border.color {Soft{duration:92}}
                                            MouseArea{id:rowMouse;anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.PointingHandCursor;onClicked:root.openEditor(row.index)}
                                            RowLayout{
                                                anchors.fill:parent;anchors.leftMargin:9;anchors.rightMargin:5;spacing:5
                                                CodeText{
                                                    font.pixelSize:11;color:row.highlighted?root.valueInk:root.dim;Layout.rightMargin:4
                                                    text:row.modelData.when.slice(0,-1)
                                                    MouseArea{anchors.fill:parent;anchors.margins:-3;cursorShape:Qt.PointingHandCursor;onClicked:studio.seek(row.modelData.begin-root.d.start)}
                                                }
                                                ColumnLayout{
                                                    Layout.fillWidth:true;Layout.minimumWidth:0;spacing:1
                                                    Txt{text:row.modelData.text;Layout.fillWidth:true;Layout.minimumWidth:0;font.weight:row.highlighted?Font.DemiBold:Font.Normal}
                                                    RowLayout{
                                                        visible:row.modelData.review||row.modelData.approx
                                                        Layout.fillWidth:true;Layout.minimumWidth:0;spacing:4
                                                        Glyph{visible:row.modelData.review;icon:"warning";ink:"#e2a36d";implicitWidth:12;implicitHeight:12}
                                                        Txt{visible:row.modelData.review;text:"Check timing";font.pixelSize:10;color:"#e2a36d"}
                                                        Txt{visible:row.modelData.approx;text:"≈ Word markers";font.pixelSize:10;color:"#969996";Layout.fillWidth:true;Layout.minimumWidth:0}
                                                    }
                                                }
                                                Btn{
                                                    flatLook:true;glyph:studio.playing?"mark":row.modelData.locked?"lock":"edit"
                                                    ink:root.dim
                                                    implicitWidth:27;implicitHeight:30;leftPadding:3
                                                    hint:studio.playing?"Set the line start here":"Edit line and words"
                                                    onClicked:if(studio.playing)studio.anchor(row.index);else root.openEditor(row.index)
                                                }
                                            }
                                        }
                                    }
                                }
                                Divider{}
                                RowLayout{
                                    Layout.fillWidth:true;spacing:6
                                    Btn{glyph:"file";text:"SRT / LRC";enabled:root.d.loaded;Layout.fillWidth:true;implicitHeight:34;onClicked:subDialog.open()}
                                    Btn{text:"Paste";enabled:root.d.loaded;Layout.fillWidth:true;implicitHeight:34;onClicked:root.pasteOpen()}
                                    Btn{glyph:"plus";hint:"Add a line";enabled:root.d.loaded;implicitHeight:34;onClicked:root.openEditor(-1)}
                                }
                            }
                        }
                    }
                }
            }

            Pane{
                Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumWidth:240;Layout.minimumHeight:0
                previewPanel:true;clip:true
                ColumnLayout{
                    anchors.fill:parent;anchors.margins:root.shortWindow?9:14;spacing:root.shortWindow?7:12
                    RowLayout{
                        Layout.fillWidth:true;spacing:6
                        Cap{text:"PREVIEW";Layout.fillWidth:true}
                        CodeText{visible:root.width>780;text:"9:16";color:root.faint}
                        Btn{
                            glyph:"bounds";selected:root.bounds;flatLook:true;implicitHeight:27
                            hint:"Show safe area in the editor"
                            onClicked:root.bounds=!root.bounds
                        }
                    }
                    Item{
                        id:stageBox
                        Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:0
                        Rectangle{
                            id:frame
                            anchors.centerIn:parent
                            width:Math.floor(Math.min(parent.width,parent.height*9/16))
                            height:Math.floor(width*16/9)
                            color:"#0e1010"
                            clip:true
                            ScenePreview {objectName:"preview";anchors.fill:parent;visible:root.d.loaded}
                            Rectangle{
                                anchors.fill:parent
                                visible:!root.d.loaded
                                gradient:Gradient{
                                    GradientStop{position:0;color:"#1c1b18"}
                                    GradientStop{position:.52;color:"#141515"}
                                    GradientStop{position:1;color:"#0e1010"}
                                }
                                Canvas{
                                    anchors.fill:parent
                                    onWidthChanged:requestPaint()
                                    onHeightChanged:requestPaint()
                                    onPaint:{
                                        let c=getContext("2d");c.reset()
                                        c.fillStyle="#292925"
                                        for(let i=12;i<width;i+=16)for(let j=12;j<height;j+=16)c.fillRect(i,j,1.2,1.2)
                                        let y=height*.36
                                        for(let k=-21;k<=21;++k){
                                            let h=(4+Math.pow(.5+.5*Math.cos(k*1.33),2)*42+12*Math.cos(k*.55))*Math.exp(-Math.abs(k)*.078)
                                            c.fillStyle=(Math.abs(k)<10)?"#b9a37f":"#786b55"
                                            c.fillRect(width/2+k*width/49,y-h/2,Math.max(1.5,width/110),Math.max(3,h))
                                        }
                                    }
                                }
                                Column{
                                    anchors.horizontalCenter:parent.horizontalCenter;y:parent.height*.455
                                    width:parent.width;spacing:root.shortWindow?7:11
                                    Txt{text:"Add a track";anchors.horizontalCenter:parent.horizontalCenter;font.pixelSize:Math.min(19,frame.width/11);font.weight:Font.DemiBold}
                                    Txt{text:"Drop an MP3 or WAV here";anchors.horizontalCenter:parent.horizontalCenter;color:root.dim;font.pixelSize:Math.min(12,frame.width/14)}
                                    Btn{
                                        objectName:"chooseButton";primary:true;glyph:"music";text:"Choose file";implicitHeight:36
                                        anchors.horizontalCenter:parent.horizontalCenter
                                        onClicked:trackDialog.open()
                                    }
                                }
                            }
                            Rectangle{
                                visible:root.d.loaded&&!studio.playing&&studio.position===0&&!root.d.visual&&!root.d.lines.length
                                anchors.fill:parent;color:root.videoBases[root.d.style.palette]||"#101113"
                                Column{
                                    width:parent.width-18;anchors.centerIn:parent;spacing:13
                                    Glyph{icon:"wave";width:40;height:40;ink:root.videoAccent;anchors.horizontalCenter:parent.horizontalCenter}
                                    CodeText{text:root.d.title.toUpperCase();width:parent.width;horizontalAlignment:Text.AlignHCenter;font.pixelSize:16}
                                    Txt{text:root.d.visual?"Music only":root.d.lines.length?"Press Space to preview":"Click Create";color:root.dim;anchors.horizontalCenter:parent.horizontalCenter}
                                }
                                MouseArea{anchors.fill:parent;cursorShape:Qt.PointingHandCursor;onClicked:studio.toggle()}
                            }
                            Rectangle{
                                visible:root.bounds
                                x:parent.width*.055;y:parent.height*.087
                                width:parent.width*(.945-root.d.style.right/100)
                                height:parent.height*(.913-root.d.style.bottom/100)
                                border.width:1;border.color:"#99d2c4a9";color:"transparent"
                            }
                            Rectangle{anchors.fill:parent;border.color:"#35342f";border.width:1;color:"transparent"}
                        }
                        Rectangle{
                            anchors.fill:parent;visible:drop.containsDrag
                            color:"#e01e201f";border.color:root.accent;radius:12
                            Head{text:"Drop your file";anchors.centerIn:parent;color:"#d0bea0"}
                        }
                    }
                    Pane{
                        visible:root.workspaceLayout==="signal"
                        Layout.fillWidth:true;Layout.preferredHeight:root.shortWindow?68:84
                        ColumnLayout{
                            anchors.fill:parent;anchors.margins:7;spacing:2
                            RowLayout{
                                Layout.fillWidth:true
                                Cap{text:"SIGNAL  /  TIMING";Layout.fillWidth:true}
                                CodeText{text:studio.time(root.currentMs,false);color:root.valueInk}
                            }
                            Item{id:signalWaveHost;objectName:"signalWaveHost";Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:42}
                        }
                    }
                }
            }
            Item{
                id:sideHost
                visible:!root.compact
                Layout.preferredWidth:Math.min(327,Math.max(283,root.width*.231))
                Layout.maximumWidth:Math.min(327,Math.max(283,root.width*.231))
                Layout.fillHeight:true;Layout.minimumHeight:0
            }
        }
        Pane{
            enabled:!root.updateIslandInstalling
            visible:root.workspaceLayout==="assembly"
            Layout.fillWidth:true;Layout.preferredHeight:root.shortWindow?68:84
            Layout.leftMargin:root.shortWindow?10:16;Layout.rightMargin:Layout.leftMargin;Layout.bottomMargin:10
            ColumnLayout{
                anchors.fill:parent;anchors.leftMargin:12;anchors.rightMargin:12;anchors.topMargin:7;anchors.bottomMargin:7;spacing:2
                RowLayout{
                    Layout.fillWidth:true
                    Cap{text:"TIMELINE";Layout.fillWidth:true}
                    CodeText{text:studio.time(root.d.start,false)+"  —  "+studio.time(root.d.end,false);color:root.dim}
                }
                Item{id:assemblyWaveHost;objectName:"assemblyWaveHost";Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:42}
            }
        }
        Rectangle{
            enabled:!root.updateIslandInstalling
            Layout.fillWidth:true;Layout.preferredHeight:root.shortWindow?66:86
            color:"#0d0e0f"
            Rectangle{width:parent.width;height:1;color:root.edge}
            RowLayout{
                anchors.fill:parent;anchors.leftMargin:root.compact?14:23;anchors.rightMargin:anchors.leftMargin
                spacing:root.compact?8:14
                Btn{glyph:"start";flatLook:true;hint:"Back to the start";enabled:root.d.loaded;onClicked:studio.seek(0)}
                Btn{
                    objectName:"playButton";glyph:studio.playing?"pause":"play";primary:true
                    enabled:root.d.loaded;implicitWidth:42;implicitHeight:42;hint:studio.playing?"Pause  ·  Space":"Play  ·  Space"
                    onClicked:studio.toggle()
                }
                Row{
                    spacing:6
                    CodeText{text:studio.time(root.currentMs,false);font.pixelSize:13}
                    CodeText{text:"/";color:root.faint}
                    CodeText{text:studio.time(root.d.total,false);color:root.dim;font.pixelSize:13}
                }
                Item {
                    id:inlineWaveHost;objectName:"inlineWaveHost"
                    visible:root.workspaceLayout==="studio"
                    Layout.fillWidth:true;Layout.minimumWidth:84;Layout.preferredHeight:48
                }
                Item{visible:root.workspaceLayout!=="studio";Layout.fillWidth:true;Layout.minimumWidth:0}
                Rectangle{implicitHeight:30;implicitWidth:1;color:root.edge}
                Column{
                    spacing:4
                    Txt{text:root.compact?"1080 × 1920":"1080 × 1920   ·   60 FPS";font.weight:Font.Medium;font.pixelSize:12}
                    Txt{text:root.compact?"60 FPS · MP4":"MP4   /   H.264   /   AAC";font.pixelSize:11;color:root.faint}
                }
                Btn{visible:!root.compact;glyph:"folder";hint:"Export folder";onClicked:folderDialog.open();flatLook:true}
            }
        }
    }
    Item {
        id: rangeBar
        objectName: "rangeBar"
        parent:root.workspaceLayout==="assembly"?assemblyWaveHost:root.workspaceLayout==="signal"?signalWaveHost:inlineWaveHost
        anchors.fill:parent
        readonly property real inset: 13
        readonly property real span: Math.max(1,width - 2*inset)
        readonly property real leftX: loc(root.d.start)
        readonly property real rightX: loc(root.d.end)
        readonly property bool closeHandles: rightX-leftX<27
        readonly property real inY: height/2-(closeHandles?11:0)
        readonly property real outY: height/2+(closeHandles?11:0)
        function loc(ms) {return inset+span*ms/Math.max(1,root.d.total)}
        function sourceAt(pos) {
            return Math.max(0,Math.min(root.d.total,Math.round((pos-inset)*root.d.total/span)))
        }
        Canvas {
            id:wave;anchors.fill:parent
            onWidthChanged:requestPaint()
            onHeightChanged:requestPaint()
            onPaint:{
                let c=getContext("2d");c.reset()
                const a=root.d.points
                const x=rangeBar.loc(root.currentMs)
                const n=Math.max(20,Math.floor(rangeBar.span/3.5))
                const start=rangeBar.leftX, end=rangeBar.rightX
                for(let i=0;i<n;i++){
                    let h=a.length>0?Math.max(3,34*a[Math.floor(a.length*i/n)]):3
                    let px=rangeBar.inset+rangeBar.span*i/n
                    c.fillStyle=(px>=start && px<=x && root.d.loaded)?"#b09a77":"#525655"
                    c.fillRect(px,(height-h)/2,2.2,h)
                }
                if(root.d.loaded){
                    c.fillStyle="rgba(4,4,8,0.66)"
                    c.fillRect(rangeBar.inset,0,start-rangeBar.inset,height)
                    c.fillRect(end,0,width-rangeBar.inset-end,height)
                    c.fillStyle="#ae9977"
                    c.fillRect(start-.65,6,1.3,height-12)
                    c.fillRect(end-.65,6,1.3,height-12)
                }
            }
        }
        component Handle: Rectangle {
            required property bool atStart
            readonly property real center: atStart?rangeBar.leftX:rangeBar.rightX
            readonly property real mid: atStart?rangeBar.inY:rangeBar.outY
            visible:root.d.loaded
            x:center-width/2; y:mid-height/2
            width:rangeBar.closeHandles?20:23;height:width;radius:width/2
            color:waveArea.edge===(atStart?1:2)?"#d5c19c":"#bca486"
            border.width:1.2;border.color:"#d0bea0"
            Accessible.role:Accessible.Slider
            Accessible.name:atStart?"Clip start":"Clip end"
            Accessible.description:studio.time(atStart?root.d.start:root.d.end)
            Rectangle {
                anchors.centerIn:parent; width:3;height:10;radius:1.5;color:"#28241e"
            }
        }
        Handle {objectName:"clipIn";atStart:true}
        Handle {objectName:"clipOut";atStart:false}
        // The playhead is separate from the trim endpoints, including at zero.
        Rectangle {
            objectName:"playhead"
            visible:root.d.loaded;x:rangeBar.loc(root.currentMs)-1
            width:2;height:parent.height;color:"#ffffff"
        }
        MouseArea{
            id:waveArea;objectName:"waveArea";anchors.fill:parent
            enabled:root.d.loaded&&!studio.busy;preventStealing:true;hoverEnabled:true
            property int edge:0
            property bool resume:false
            property real offsetX:0
            property real heldX:0
            property bool dragged:false
            function hit(mx,my) {
                const l=Math.hypot(mx-rangeBar.leftX,my-rangeBar.inY)
                const r=Math.hypot(mx-rangeBar.rightX,my-rangeBar.outY)
                if(Math.min(l,r)>16)return 0
                return l<r?1:2
            }
            cursorShape:edge||hit(mouseX,mouseY)?Qt.SizeHorCursor:Qt.PointingHandCursor
            function moveTo(pos) {
                let ms=rangeBar.sourceAt(pos-offsetX)
                const gap=Math.min(50,root.d.total)
                if(edge===1)studio.trim(Math.min(ms,root.d.end-gap),root.d.end)
                else if(edge===2)studio.trim(root.d.start,Math.max(ms,root.d.start+gap))
                else studio.seek(ms-root.d.start)
            }
            onPressed:function(m) {
                root.contentItem.forceActiveFocus()
                resume=studio.playing
                if(resume)studio.pause()
                heldX=m.x;dragged=false
                edge=hit(m.x,m.y)
                offsetX=edge===0?0:m.x-(edge===1?rangeBar.leftX:rangeBar.rightX)
                if(!edge)moveTo(m.x)
            }
            onPositionChanged:function(m) {
                if(!pressed)return
                if(m.x!==heldX)dragged=true
                if(!edge||dragged)moveTo(m.x)
            }
            onReleased:function(m) {
                if(!edge||dragged||m.x!==heldX)moveTo(m.x)
                edge=0
                if(resume&&studio.position<root.d.duration)studio.toggle()
            }
            onCanceled:{edge=0;resume=false}
        }
    }

    Pane{
        enabled:!root.updateIslandInstalling
        parent:root.compact?leftHost:sideHost
        anchors.fill:parent
        visible:!root.compact||root.sideTab===1
        clip:true
        ColumnLayout{
            anchors.fill:parent;anchors.margins:16;spacing:12
            RowLayout{
                Layout.fillWidth:true
                Head{text:"Appearance";Layout.fillWidth:true}
                Btn{glyph:"reset";flatLook:true;hint:"Reset appearance";implicitHeight:28;onClicked:studio.resetStyle()}
                Btn{objectName:"appearanceToggle";glyph:root.controlsCollapsed?"down":"up";flatLook:true;hint:"Show or hide effects";implicitHeight:28;onClicked:root.controlsCollapsed=!root.controlsCollapsed}
            }
            Divider{}
            Flickable{
                id:styleScroll
                property real openRatio:root.controlsCollapsed?0:1
                Behavior on openRatio {Ease{duration:145}}
                opacity:openRatio;visible:openRatio>0
                Layout.maximumHeight:openRatio*root.height
                Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:0
                contentWidth:width;contentHeight:styleList.implicitHeight
                boundsBehavior:Flickable.StopAtBounds;clip:true
                ScrollBar.vertical:ScrollBar{}
                Inset{first:typeHead;last:rateControl}
                Inset{first:lightHead;last:particleControl}
                Inset{first:safeHead;last:guideControl}
                ColumnLayout{
                    id:styleList;width:styleScroll.width-7;spacing:Math.max(7,Math.min(15,Math.floor((styleScroll.height-419)/14)))
                    RowLayout{
                        Layout.fillWidth:true;spacing:8
                        Txt{text:"Template";font.pixelSize:13;Layout.preferredWidth:61;color:root.dim}
                        LookPicker{
                            id:templatePicker;objectName:"templatePicker";field:"template"
                            Accessible.name:"Video template"
                            ids:studio.templateIds
                            labels:["Terminal","Highlight","Timeline","Orbit","Stack","Pulse","Split","Ribbon","Echo","Meter"]
                        }
                    }
                    RowLayout{
                        Layout.fillWidth:true;spacing:8
                        Txt{text:"Palette";font.pixelSize:13;Layout.preferredWidth:61;color:root.dim}
                        LookPicker{
                            id:palettePicker;objectName:"palettePicker";field:"palette"
                            Accessible.name:"Video palette"
                            ids:studio.paletteIds
                            labels:["Charcoal","Graphite","Dark Burgundy","Dark Violet","Classic Red","Lagoon","Ember","Cobalt","Rose","Lime"]
                        }
                    }
                    Check{
                        objectName:"fractureSwitch"
                        visible:root.d.style["template"]==="orbit"
                        text:"Fractured Orbit  ·  Experimental";checked:root.d.style.fracturedOrbit
                        onToggled:studio.style("fracturedOrbit",checked?1:0)
                    }
                    Item{implicitHeight:1}
                    Cap{id:typeHead;text:"TEXT";Layout.leftMargin:10}
                    Meter{label:"Text size";key:"size";lower:65;upper:140;Layout.leftMargin:10;Layout.rightMargin:10}
                    Meter{id:rateControl;label:"Typing speed";key:"speed";lower:50;upper:200;Layout.leftMargin:10;Layout.rightMargin:10}
                    Item{implicitHeight:9}
                    Cap{id:lightHead;text:"LIGHT AND MOTION";Layout.leftMargin:10}
                    Meter{label:"Glow";key:"glow";Layout.leftMargin:10;Layout.rightMargin:10}
                    Meter{label:"Bass response";key:"bass";Layout.leftMargin:10;Layout.rightMargin:10}
                    Meter{label:"Camera motion";key:"motion";Layout.leftMargin:10;Layout.rightMargin:10}
                    Meter{id:particleControl;label:"Particles";key:"particles";upper:150;units:"";Layout.leftMargin:10;Layout.rightMargin:10}
                    Item{implicitHeight:9}
                    Cap{id:safeHead;text:"SAFE AREA";Layout.leftMargin:10}
                    Meter{label:"Right margin";key:"right";lower:5;upper:30;Layout.leftMargin:10;Layout.rightMargin:10}
                    Meter{label:"Bottom margin";key:"bottom";lower:10;upper:32;Layout.leftMargin:10;Layout.rightMargin:10}
                    Check{id:guideControl;text:"Show guides in preview";checked:root.bounds;onToggled:root.bounds=checked;Layout.leftMargin:10}
                    Item{implicitHeight:2}
                }
            }
            Divider{visible:!root.controlsCollapsed}
            RowLayout{
                Layout.fillWidth:true
                Head{text:"Audio";Layout.fillWidth:true}
                CodeText{visible:root.soundCollapsed;text:String(root.d.outputGainDb).replace("-","−")+" dB";color:root.dim}
                Btn{objectName:"soundToggle";glyph:root.soundCollapsed?"down":"up";flatLook:true;hint:"Show or hide audio settings";implicitHeight:28;onClicked:root.soundCollapsed=!root.soundCollapsed}
            }
            ColumnLayout{
                Layout.fillWidth:true
                property real openRatio:root.soundCollapsed?0:1
                Behavior on openRatio {Ease{duration:135}}
                opacity:openRatio;visible:openRatio>0;spacing:7;clip:true
                Layout.maximumHeight:openRatio*implicitHeight
                Layout.minimumHeight:0
                Meter{label:"MP4 volume";key:"outputGainDb";lower:-18;upper:0;units:" dB"}
                Meter{label:"Preview volume";key:"previewVolume";lower:0;upper:100}
                Txt{
                    text:studio.audioLabel;Layout.fillWidth:true;Layout.minimumWidth:0;color:root.dim;font.pixelSize:11
                    ToolTip.visible:audioHover.hovered;ToolTip.text:studio.audioLabel
                    HoverHandler{id:audioHover}
                }
            }
            Item{visible:root.controlsCollapsed;Layout.fillHeight:true}
            Rectangle{
                Layout.fillWidth:true;implicitHeight:44;color:"#111213";radius:9
                RowLayout{
                    anchors.fill:parent;anchors.leftMargin:12;anchors.rightMargin:12;spacing:8
                    Rectangle{implicitWidth:7;implicitHeight:7;radius:4;color:root.d.model!=="Model unavailable"?"#95ae9c":"#e2a36d"}
                    Txt{text:root.d.model;font.pixelSize:12;color:root.dim;Layout.fillWidth:true}
                    Btn{flatLook:true;glyph:"dots";hint:"Model and cache";onClicked:{options.section=2;options.open()}}
                }
            }
        }
    }
    DropArea{
        id:drop
        anchors.fill:parent;enabled:!studio.busy
        onDropped:function(e){if(e.hasUrls && e.urls.length){root.openLocal(e.urls[0]);e.acceptProposedAction()}}
    }

    // Qt Basic uses the light role for its header/footer and an uncoloured
    // Rectangle for breadcrumbs. Restrict these overrides to open pickers.
    component OpenPicker: FileDialog {
        id:picker
        options:FileDialog.DontUseNativeDialog
        property string pickerKind:"project"
        onVisibleChanged:if(visible){
            const path=studio.pickerFolder(pickerKind)
            if(String(path)!=="")currentFolder=path
            Qt.callLater(picker.decorate)
        }
        function decorate() {
            if(!visible)return
            const page=studio.pickerSurface()
            if(!page)return
            function tint(item) {
                if(item.palette!==undefined){
                    item.palette.window="#171818"
                    item.palette.windowText="#e9e9e7"
                    item.palette.base="#101112"
                    item.palette.button="#252625"
                    item.palette.buttonText="#e9e9e7"
                    item.palette.text="#e9e9e7"
                    item.palette.dark="#323332"
                    item.palette.light="#212222"
                    item.palette.midlight="#30312e"
                    item.palette.highlight="#a38e6e"
                    item.palette.highlightedText="#ede4d5"
                }
                if(item.background && item.background.radius!==undefined)
                    item.background.radius=8
                if(item.upButton && item.background){
                    item.background.color="#111212"
                    item.background.border.color="#373833"
                    item.upButton.icon.color="#d0bea0"
                }
                if(item.indicator&&item.indicator.color!==undefined)
                    item.indicator.color="#c4c5c2"
                if(item.children)for(const child of item.children)tint(child)
            }
            tint(page)
            if(page.parent && page.parent!==root.contentItem && page.parent.palette)
                page.parent.palette.light="#212222"
        }
    }
    OpenPicker{
        id:openDialog;objectName:"projectPicker";title:"Open a project or track"
        pickerKind:"project"
        nameFilters:["Projects and audio (*.studio *.STUDIO *.clsproj *.CLSPROJ *.mp3 *.MP3 *.wav *.WAV)","Projects (*.studio *.STUDIO *.clsproj *.CLSPROJ)","Music (*.mp3 *.MP3 *.wav *.WAV)","All files (*)"]
        onAccepted:{studio.rememberPickerFolder(pickerKind,selectedFile.toString());root.openLocal(selectedFile)}
    }
    OpenPicker{
        id:trackDialog;objectName:"trackPicker";title:"Choose a track";pickerKind:"track"
        nameFilters:["Audio (*.mp3 *.MP3 *.wav *.WAV)","All files (*)"]
        onAccepted:{studio.rememberPickerFolder(pickerKind,selectedFile.toString());root.openLocal(selectedFile)}
    }
    OpenPicker{
        id:subDialog;title:"Import subtitles";pickerKind:"subtitles";nameFilters:["Subtitles (*.srt *.SRT *.lrc *.LRC)"]
        onAccepted:{studio.rememberPickerFolder(pickerKind,selectedFile.toString());root.openLocal(selectedFile)}
    }
    OpenPicker{
        id:saveDialog;objectName:"savePicker";title:"Save project";pickerKind:"project";fileMode:FileDialog.SaveFile
        nameFilters:["Echo Labs Studio (*.studio)"];defaultSuffix:"studio"
        onAccepted:{if(studio.save(selectedFile.toString())&&root.afterSave)root.switchFile();root.afterSave=false}
        onRejected:{root.afterSave=false;if(root.pending===":update")root.pending=""}
    }
    OpenPicker{
        id:movieDialog;title:"Save a copy";pickerKind:"movie";fileMode:FileDialog.SaveFile
        nameFilters:["MP4 video (*.mp4)"];defaultSuffix:"mp4"
        onAccepted:{studio.rememberPickerFolder(pickerKind,selectedFile.toString());studio.copyOutput(selectedFile.toString())}
    }
    OpenPicker{
        id:modelDialog;objectName:"modelPicker";title:"Choose a multilingual Whisper model";pickerKind:"model";nameFilters:["Whisper model (*.bin *.BIN)","All files (*)"]
        onAccepted:{studio.rememberPickerFolder(pickerKind,selectedFile.toString());studio.install(selectedFile.toString())}
    }
    OpenPicker{
        id:audioDialog;title:"Locate the original recording";pickerKind:"track";nameFilters:["Music (*.mp3 *.MP3 *.wav *.WAV)","All files (*)"]
        onAccepted:{studio.rememberPickerFolder(pickerKind,selectedFile.toString());studio.relink(selectedFile.toString())}
    }
    FolderDialog{
        options:FolderDialog.DontUseNativeDialog
        id:folderDialog;title:"Choose export folder"
        onVisibleChanged:if(visible)currentFolder=studio.pickerFolder("export")
        onAccepted:studio.setFolder(selectedFolder.toString())
    }
    Sheet{
        id:metadata
        contentItem:ColumnLayout{
            spacing:12
            SheetTitle{title:"Track details";sheet:metadata}
            Txt{text:"Title";color:root.dim}
            Input{id:nameField;Layout.fillWidth:true;maximumLength:256}
            Txt{text:"Artist";color:root.dim}
            Input{id:artistField;Layout.fillWidth:true;maximumLength:256}
            Notes{text:root.d.file}
            Btn{text:"Apply";primary:true;Layout.alignment:Qt.AlignRight;onClicked:{studio.setTag(nameField.text,artistField.text);metadata.close()}}
        }
    }
    component SettingsNav: Button {
        id: nav
        property int sectionIndex:0
        property string glyph:""
        readonly property bool chosen:options.section===sectionIndex
        Layout.fillWidth:true;implicitHeight:38
        padding:9;leftPadding:10;rightPadding:8
        hoverEnabled:true;focusPolicy:Qt.TabFocus
        onClicked:options.section=sectionIndex
        background:Rectangle{
            radius:7;color:nav.chosen?"#29292b":nav.hovered?"#202022":"transparent"
            border.color:nav.visualFocus?root.accent:nav.chosen?"#38383a":"transparent"
            Behavior on color{Soft{}}
        }
        contentItem:RowLayout{
            spacing:8
            Glyph{icon:nav.glyph;ink:nav.chosen?root.fg:root.dim;Layout.preferredWidth:16;Layout.preferredHeight:16}
            Txt{text:nav.text;color:nav.chosen?root.fg:root.dim;font.pixelSize:12;Layout.fillWidth:true;Layout.minimumWidth:0}
        }
        Accessible.name:text
        HoverHandler{cursorShape:Qt.PointingHandCursor}
    }
    component SettingsTile: Button {
        id:tile
        required property string layoutId
        property string summary:""
        readonly property bool chosen:root.workspaceLayout===layoutId
        Layout.fillWidth:true;implicitHeight:82
        padding:11;hoverEnabled:true;focusPolicy:Qt.TabFocus
        Accessible.name:text
        Accessible.role:Accessible.RadioButton
        Accessible.checked:chosen
        onClicked:studio.setWorkspaceLayout(layoutId)
        background:Rectangle{
            radius:10;color:tile.chosen?"#242426":tile.hovered?"#1e1e21":"#19191b"
            border.color:tile.visualFocus?root.accent:tile.chosen?"#6e6e70":"#353537"
            Behavior on color{Soft{}}
        }
        contentItem:RowLayout{
            spacing:12
            Rectangle{
                Layout.preferredWidth:100;Layout.preferredHeight:58;radius:6;color:"#111112";border.color:"#343437"
                Canvas{
                    anchors.fill:parent;anchors.margins:4
                    onWidthChanged:requestPaint();onHeightChanged:requestPaint()
                    onPaint:{
                        const c=getContext("2d");c.reset();c.scale(width/100,height/54)
                        function box(x,y,w,h,color){c.fillStyle=color;c.fillRect(x,y,w,h)}
                        box(0,0,100,6,"#303033")
                        const a=tile.layoutId==="assembly", b=tile.layoutId==="signal"
                        const body=a?30:37, center=b?22:body
                        box(0,9,26,body,"#29292c");box(75,9,25,body,"#29292c")
                        box(29,9,43,body,"#1b1b1d")
                        box(43,11,15,center-4,"#39393b")
                        for(let i=0;i<4;i++){box(3,13+i*5,18,1,"#6b6b6d");box(78,13+i*5,16,1,"#555558")}
                        if(a){box(0,41,100,7,"#353538");for(let i=2;i<99;i+=4)box(i,43,1,3+(i%3),"#929296")}
                        else if(b){box(30,34,41,11,"#353538");for(let i=32;i<70;i+=3)box(i,37,1,3+(i%3),"#929296")}
                        box(0,a?50:48,100,a?4:6,"#29292c")
                        if(!a&&!b)for(let i=17;i<82;i+=4)box(i,50,1,2+(i%3),"#777779")
                    }
                }
            }
            ColumnLayout{
                Layout.fillWidth:true;Layout.minimumWidth:0;spacing:4
                Txt{text:tile.text;font.weight:Font.DemiBold;font.pixelSize:13;Layout.fillWidth:true}
                Txt{text:tile.summary;color:root.dim;font.pixelSize:11;wrapMode:Text.WordWrap;elide:Text.ElideNone;Layout.fillWidth:true;Layout.minimumWidth:0}
            }
            Rectangle{
                Layout.preferredWidth:16;Layout.preferredHeight:16;radius:8;color:"transparent"
                border.color:tile.chosen?"#dbdbd8":"#5b5b5e"
                Rectangle{anchors.centerIn:parent;width:8;height:8;radius:4;color:"#e4e4e2";visible:tile.chosen}
            }
        }
        HoverHandler{cursorShape:Qt.PointingHandCursor}
    }
    Sheet{
        id:options;objectName:"settingsSheet";size:812
        property int section:0
        height:Math.min(600,root.height-52)
        padding:0
        background:Rectangle{
            radius:18;color:"#141416";border.color:"#39393b"
            Rectangle{anchors.top:parent.top;anchors.topMargin:1;anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-36;height:1;color:"#22ffffff"}
        }
        contentItem:ColumnLayout{
            spacing:0
            RowLayout{
                Layout.fillWidth:true;Layout.leftMargin:22;Layout.rightMargin:18;Layout.topMargin:17;Layout.bottomMargin:15
                ColumnLayout{
                    spacing:4;Layout.fillWidth:true
                    Head{text:"Studio settings";font.pixelSize:19}
                    Txt{text:"Project, local tools and workspace";color:root.dim;font.pixelSize:12}
                }
                Item{Layout.fillWidth:true;Layout.minimumWidth:0}
                Btn{objectName:"settingsClose";glyph:"close";hint:"Close settings";flatLook:true;onClicked:options.close()}
            }
            Divider{}
            RowLayout{
                Layout.fillWidth:true;Layout.fillHeight:true;spacing:0;Layout.minimumHeight:0
                ColumnLayout{
                    Layout.preferredWidth:options.width<720?166:186
                    Layout.maximumWidth:Layout.preferredWidth;Layout.minimumWidth:Layout.preferredWidth
                    Layout.fillHeight:true;Layout.margins:12;spacing:6
                    Cap{text:"GENERAL";Layout.leftMargin:10;Layout.topMargin:4;Layout.bottomMargin:3}
                    SettingsNav{objectName:"settingsProject";sectionIndex:0;glyph:"file";text:"Project"}
                    SettingsNav{objectName:"settingsExport";sectionIndex:1;glyph:"folder";text:"Export"}
                    SettingsNav{objectName:"settingsTranscription";sectionIndex:2;glyph:"wave";text:"Local transcription"}
                    SettingsNav{objectName:"settingsUpdates";sectionIndex:3;glyph:"reset";text:"Updates"}
                    Item{implicitHeight:10}
                    Cap{text:"INTERFACE";Layout.leftMargin:10;Layout.bottomMargin:3}
                    SettingsNav{objectName:"settingsWorkspace";sectionIndex:4;glyph:"bounds";text:"Appearance"}
                    Item{Layout.fillHeight:true}
                    Txt{text:"ECHO LABS STUDIO";color:root.faint;font.pixelSize:10;font.letterSpacing:1.0;Layout.leftMargin:9;Layout.fillWidth:true}
                }
                Rectangle{Layout.preferredWidth:1;Layout.fillHeight:true;color:"#2b2b2d"}
                StackLayout{
                    currentIndex:options.section;Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumWidth:0;Layout.margins:20
                    ColumnLayout{
                        spacing:15
                        Head{text:"Project";font.pixelSize:18;Layout.fillWidth:true}
                        Notes{text:"Open an existing project or save a copy of the current one."}
                        Divider{}
                        Rectangle{
                            Layout.fillWidth:true;implicitHeight:67;radius:9;color:"#19191b";border.color:"#303032"
                            RowLayout{
                                anchors.fill:parent;anchors.margins:12;spacing:12
                                Glyph{icon:"file";ink:root.dim;Layout.preferredWidth:22;Layout.preferredHeight:22}
                                ColumnLayout{
                                    spacing:4;Layout.fillWidth:true;Layout.minimumWidth:0
                                    Txt{text:root.d.loaded?root.d.title:"No project open";font.weight:Font.DemiBold;Layout.fillWidth:true}
                                    Txt{text:root.d.projectFile||"Choose a project or track to get started.";font.pixelSize:11;color:root.dim;elide:Text.ElideMiddle;Layout.fillWidth:true}
                                }
                            }
                        }
                        RowLayout{
                            Layout.fillWidth:true;spacing:8
                            Btn{objectName:"settingsOpen";text:"Open project";glyph:"folder";Layout.fillWidth:true;onClicked:{options.close();openDialog.open()}}
                            Btn{objectName:"settingsSaveAs";text:"Save as…";glyph:"save";enabled:root.d.loaded&&!studio.busy;primary:enabled;Layout.fillWidth:true;onClicked:{options.close();root.saveFile(true,false)}}
                        }
                        Notes{text:"Projects use .studio; existing .clsproj files can still be opened."}
                        Item{Layout.fillHeight:true}
                    }
                    ColumnLayout{
                        spacing:15
                        Head{text:"Export";font.pixelSize:18;Layout.fillWidth:true}
                        Notes{text:"Choose the folder where exported videos are saved."}
                        Divider{}
                        Cap{text:"OUTPUT FOLDER"}
                        Rectangle{
                            Layout.fillWidth:true;implicitHeight:45;radius:8;color:"#101112";border.color:"#353538"
                            RowLayout{
                                anchors.fill:parent;anchors.leftMargin:11;anchors.rightMargin:5;spacing:8
                                Glyph{icon:"folder";ink:root.dim;Layout.preferredWidth:17;Layout.preferredHeight:17}
                                CodeText{
                                    id:outputPath;objectName:"settingsOutputPath";text:root.d.folder;elide:Text.ElideMiddle;Layout.fillWidth:true;Layout.minimumWidth:0
                                    ToolTip.visible:outputHover.hovered;ToolTip.text:root.d.folder;ToolTip.delay:420
                                    HoverHandler{id:outputHover}
                                }
                                Rectangle{implicitHeight:22;implicitWidth:1;color:"#343437"}
                                Btn{objectName:"settingsBrowse";glyph:"folder";text:"Browse";hint:"Choose export folder";flatLook:true;implicitHeight:34;onClicked:{options.close();folderDialog.open()}}
                            }
                        }
                        Notes{text:"1080 × 1920  ·  60 FPS  ·  MP4 / H.264 / AAC"}
                        Item{Layout.fillHeight:true}
                    }
                    ColumnLayout{
                        spacing:15
                        Head{text:"Local transcription";font.pixelSize:18;Layout.fillWidth:true}
                        Notes{text:"Manage the model used to recognize audio. Audio and lyrics stay on this computer."}
                        Divider{}
                        Rectangle{
                            Layout.fillWidth:true;implicitHeight:74;radius:9;color:"#19191b";border.color:"#303032"
                            RowLayout{
                                anchors.fill:parent;anchors.margins:12;spacing:12
                                Rectangle{
                                    Layout.preferredWidth:36;Layout.preferredHeight:36;radius:8;color:"#262629"
                                    Glyph{anchors.centerIn:parent;icon:"wave";ink:root.dim;width:20;height:20}
                                }
                                ColumnLayout{
                                    Layout.fillWidth:true;Layout.minimumWidth:0;spacing:5
                                    Txt{text:root.d.model;font.weight:Font.DemiBold;font.pixelSize:13;Layout.fillWidth:true}
                                    RowLayout{
                                        spacing:6
                                        Rectangle{implicitHeight:7;implicitWidth:7;radius:4;color:root.d.model!=="Model unavailable"?"#95ae9c":"#d5a477"}
                                        Txt{text:root.d.model!=="Model unavailable"?"Detected locally":"Import required";color:root.dim;font.pixelSize:11;Layout.fillWidth:true}
                                    }
                                }
                            }
                        }
                        RowLayout{
                            Layout.fillWidth:true;spacing:8
                            Btn{objectName:"settingsImport";text:"Import model";glyph:"plus";enabled:!studio.busy;Layout.fillWidth:true;onClicked:{options.close();modelDialog.open()}}
                            Btn{objectName:"settingsClearCache";text:"Clear cache";flatLook:true;enabled:!studio.busy;onClicked:{studio.clearCache();options.close()}}
                        }
                        Notes{text:"Whisper Large-v3 Turbo (Q5_0), Base and Small (Q5_1) are supported."}
                        Item{Layout.fillHeight:true}
                    }
                    Flickable{
                        id:updateScroll;clip:true;contentWidth:width;contentHeight:updateList.implicitHeight
                        boundsBehavior:Flickable.StopAtBounds;interactive:contentHeight>height
                        ScrollBar.vertical:ScrollBar{}
                        ColumnLayout{
                            id:updateList;width:updateScroll.width-8
                            spacing:10
                            Head{text:"Updates";font.pixelSize:18;Layout.fillWidth:true}
                            Notes{text:"Check for an official Echo Labs Studio release on GitHub."}
                            Divider{}
                            Rectangle{
                                Layout.fillWidth:true;implicitHeight:68;radius:9;color:"#19191b";border.color:"#303032"
                                RowLayout{
                                    anchors.fill:parent;anchors.margins:12;spacing:10
                                    ColumnLayout{
                                        Layout.fillWidth:true;spacing:4
                                        Txt{text:"Installed version";color:root.dim;font.pixelSize:12}
                                        Head{text:Qt.application.version;font.pixelSize:17}
                                    }
                                    Item{Layout.fillWidth:true;Layout.minimumWidth:0}
                                    Btn{
                                        objectName:"checkUpdatesButton";glyph:"reset"
                                        enabled:studio.updatesEnabled&&!studio.checkingUpdates&&!studio.busy
                                        text:studio.checkingUpdates?"Checking…":"Check for updates"
                                        onClicked:{options.close();studio.checkUpdates()}
                                    }
                                }
                            }
                            Cap{text:"OFFICIAL UPDATE SOURCE"}
                            CodeText{
                                objectName:"settingsUpdateSource";text:studio.updateSource;elide:Text.ElideMiddle;Layout.fillWidth:true;Layout.minimumWidth:0
                                ToolTip.visible:sourceHover.hovered;ToolTip.text:studio.updateSource
                                HoverHandler{id:sourceHover}
                            }
                            Divider{}
                            Check{
                                objectName:"settingsAutoUpdates";text:"Check automatically";enabled:studio.updatesEnabled
                                checked:studio.automaticUpdates;onToggled:studio.automaticUpdates=checked
                            }
                            Notes{text:studio.updatesEnabled?"First check 20 seconds after startup, then every 6 hours (4 times a day). You can always check manually.":"Update checks are disabled in this build."}
                            Notes{text:studio.lastUpdateStatus!==""?studio.lastUpdateStatus:"No update check completed yet."}
                            Btn{
                                objectName:"settingsInstallUpdate";primary:true;glyph:"arrow";Layout.alignment:Qt.AlignRight
                                visible:typeof studio.updateAvailableVersion==="string"&&studio.updateAvailableVersion!==""
                                enabled:visible&&!studio.checkingUpdates&&!studio.busy
                                text:visible?"Update to "+studio.updateAvailableVersion:"Update"
                                onClicked:{const version=studio.updateAvailableVersion;options.close();root.requestUpdate(version)}
                            }
                        }
                    }
                    ColumnLayout{
                        spacing:10
                        Head{text:"Workspace layout";font.pixelSize:18;Layout.fillWidth:true}
                        Notes{text:"Select the editor layout. Project data, video style and playback position stay unchanged."}
                        SettingsTile{objectName:"layoutStudio";layoutId:"studio";text:"Studio";summary:"Classic side panels and integrated transport."}
                        SettingsTile{objectName:"layoutAssembly";layoutId:"assembly";text:"Assembly Desk";summary:"Full-width timeline above the transport controls."}
                        SettingsTile{objectName:"layoutSignal";layoutId:"signal";text:"Signal Matrix";summary:"Waveform and timing dock directly below the preview."}
                        Item{Layout.fillHeight:true}
                    }
                }
            }
        }
    }
    Timer {
        id:offerUpdate
        interval:root.updateIslandOffer||root.updateIslandError?9000:5600
        onTriggered:{if(updateIslandOpen.hovered){restart();return}root.updateIslandActive=false}
    }
    Sheet{
        id:updateSheet;objectName:"updateSheet";size:458
        property string releaseVersion:""
        contentItem:ColumnLayout{
            spacing:16
            SheetTitle{title:"New version available · "+updateSheet.releaseVersion;sheet:updateSheet}
            Notes{text:"Studio will verify the Windows x64 ZIP from GitHub, install it next to this version and restart. This copy stays available."}
            Notes{visible:root.d.loaded;text:"Your project will be saved and reopened after the update."}
            RowLayout{
                Btn{objectName:"updateLater";text:"Later";onClicked:updateSheet.close()}
                Btn{objectName:"installUpdate";primary:true;Layout.fillWidth:true;enabled:!studio.checkingUpdates&&!studio.busy
                    text:root.d.loaded&&(!root.d.projectFile||root.d.dirty)?"Save and update":"Install and restart"
                    onClicked:{
                        updateSheet.close()
                        if(root.d.loaded&&(!root.d.projectFile||root.d.dirty)){
                            root.pending=":update"
                            root.saveFile(false,true)
                        }else studio.installUpdate(updateSheet.releaseVersion)
                    }
                }
            }
        }
    }
    Sheet{
        id:workSheet;objectName:"workSheet";closePolicy:Popup.NoAutoClose;size:480
        contentItem:ColumnLayout{
            spacing:17
            Head{text:studio.status;Layout.fillWidth:true;font.pixelSize:15;wrapMode:Text.WordWrap}
            Rectangle{
                Layout.fillWidth:true;height:6;radius:3;color:"#343534"
                Rectangle{height:parent.height;radius:3;width:parent.width*studio.progress/100;color:root.accent;Behavior on width {Ease{duration:90}}}
            }
            RowLayout{
                CodeText{text:studio.progress+"%";color:root.valueInk;Layout.fillWidth:true}
                Btn{id:cancelButton;objectName:"cancelButton";text:"Cancel";onClicked:studio.cancel()}
            }
        }
    }
    Sheet{
        id:originSheet;objectName:"originSheet"
        contentItem:ColumnLayout{
            spacing:14
            SheetTitle{title:"Subtitle timing";sheet:originSheet}
            Notes{text:"Clip times will be offset by "+studio.time(root.d.start)+". Track times start at zero."}
            Check{text:"Replace locked lines too";checked:root.replaceLocked;onToggled:root.replaceLocked=checked}
            RowLayout{
                Btn{text:"From track start";primary:true;Layout.fillWidth:true;onClicked:if(studio.importFile(root.subs,false,root.replaceLocked))originSheet.close()}
                Btn{id:importAtClip;objectName:"importAtClip";text:"From clip start";Layout.fillWidth:true;onClicked:if(studio.importFile(root.subs,true,root.replaceLocked))originSheet.close()}
            }
        }
    }
    Sheet{
        id:pasteSheet;size:510
        contentItem:ColumnLayout{
            spacing:13
            SheetTitle{title:"Paste lyrics";sheet:pasteSheet}
            Notes{text:"Enter one phrase per line. Words are matched to the transcript or spread across the clip."}
            ScrollView{
                id:pasteScroll;Layout.fillWidth:true;Layout.preferredHeight:Math.min(218,root.height*.36);clip:true
                TextArea{
                    id:pasteBox;placeholderText:"Type or paste lyrics…"
                    selectByMouse:true;wrapMode:TextEdit.Wrap;color:root.fg
                    padding:13;font.pixelSize:14
                    background:Rectangle{color:"#17191a";radius:8;border.color:"#343535"}
                }
            }
            Check{text:"Replace locked lines too";checked:root.replaceLocked;onToggled:root.replaceLocked=checked}
            Btn{primary:true;text:"Add lyrics";Layout.alignment:Qt.AlignRight;onClicked:if(studio.paste(pasteBox.text,root.replaceLocked))pasteSheet.close()}
        }
    }
    Sheet{
        id:editSheet;objectName:"editSheet";size:526
        contentItem:ColumnLayout{
            spacing:12
            SheetTitle{title:root.editIndex<0?"New line":root.wordIndex<0?"Edit line":"Edit word";sheet:editSheet}
            Input{id:lineText;objectName:"lineField";Layout.fillWidth:true;maximumLength:1500;placeholderText:"Lyrics";onAccepted:root.editApply()}
            RowLayout{
                Layout.fillWidth:true
                ColumnLayout{
                    Txt{text:"Start in track";color:root.dim}
                    ClockInput{id:fromField;objectName:"fromField";Layout.fillWidth:true}
                }
                ColumnLayout{
                    Txt{text:"End in track";color:root.dim}
                    ClockInput{id:toField;objectName:"toField";Layout.fillWidth:true}
                }
            }
            Cap{visible:root.editIndex>=0;text:"SELECT A WORD TO EDIT"}
            Flickable{
                visible:root.editIndex>=0;Layout.fillWidth:true;Layout.preferredHeight:45
                clip:true;contentHeight:height;contentWidth:chips.width;boundsBehavior:Flickable.StopAtBounds
                ScrollBar.horizontal:ScrollBar{}
                Row{
                    id:chips;spacing:6
                    Btn{text:"Full line";selected:root.wordIndex===-1;implicitHeight:34;onClicked:root.setWord(-1)}
                    Repeater{
                        model:root.editIndex>=0&&root.editIndex<root.d.lines.length?root.d.lines[root.editIndex].words:[]
                        delegate:Btn {
                            required property int index
                            required property var modelData
                            text:modelData.text;implicitHeight:34
                            selected:root.wordIndex===index;onClicked:root.setWord(index)
                        }
                    }
                }
            }
            Notes{text:"Edited times are locked and kept when you transcribe again."}
            RowLayout{
                Btn{visible:root.editIndex>=0;flatLook:true;ink:"#e39486";text:"Delete";onClicked:{let i=root.editIndex;editSheet.close();studio.remove(i)}}
                Btn{
                    visible:root.editIndex>=0;flatLook:true;glyph:"lock"
                    text:root.editIndex>=0&&root.editIndex<root.d.lines.length&&root.d.lines[root.editIndex].locked?"Unlock":"Lock"
                    onClicked:{studio.lock(root.editIndex);editSheet.close()}
                }
                Item{Layout.fillWidth:true}
                Btn{id:applyLine;objectName:"applyLine";text:"Save";primary:true;onClicked:root.editApply()}
            }
        }
    }
    Sheet{
        id:voiceSheet;size:488
        contentItem:ColumnLayout{
            spacing:15
            SheetTitle{title:"Check the vocals";sheet:voiceSheet}
            Notes{text:root.reason}
            RowLayout{
                Btn{text:"Set start";Layout.fillWidth:true;onClicked:{voiceSheet.close();root.sideTab=0;startField.forceActiveFocus();startField.selectAll()}}
                Btn{text:"Paste lyrics";Layout.fillWidth:true;onClicked:{voiceSheet.close();root.pasteOpen()}}
            }
            RowLayout{
                Btn{text:"SRT / LRC";Layout.fillWidth:true;onClicked:{voiceSheet.close();subDialog.open()}}
                Btn{text:"Create without lyrics";Layout.fillWidth:true;primary:true;onClicked:{voiceSheet.close();studio.visual(true);studio.create()}}
            }
            Btn{text:"Choose a Whisper model";flatLook:true;onClicked:{voiceSheet.close();modelDialog.open()}}
        }
    }
    Sheet{
        id:unsaved;size:500
        contentItem:ColumnLayout{
            spacing:15
            SheetTitle{title:"Save changes?";sheet:unsaved}
            Notes{text:"Your project has unsaved changes to lyrics, timing or appearance."}
            RowLayout{
                Btn{text:"Cancel";flatLook:true;onClicked:unsaved.close()}
                Item{Layout.fillWidth:true}
                Btn{id:discardButton;objectName:"discardButton";text:"Discard";onClicked:{unsaved.close();root.switchFile()}}
                Btn{text:"Save";primary:true;onClicked:{unsaved.close();root.saveFile(false,true)}}
            }
        }
    }
    Sheet{
        id:relinkSheet
        contentItem:ColumnLayout{
            spacing:14
            SheetTitle{title:"Original audio required";sheet:relinkSheet}
            Notes{text:"The file “"+root.reason+"” was moved or changed. Choose a file with the same contents. It will be verified using SHA-256."}
            Btn{text:"Choose file";glyph:"folder";primary:true;Layout.alignment:Qt.AlignRight;onClicked:{relinkSheet.close();audioDialog.open()}}
        }
    }
    Sheet{
        id:resultSheet;size:510
        contentItem:ColumnLayout{
            spacing:15
            SheetTitle{title:"Your clip is ready";sheet:resultSheet}
            RowLayout{
                Glyph{icon:"check";ink:"#95ae9c"}
                Txt{text:"Video, audio and sync verified";color:"#b3c8b6"}
            }
            Notes{text:studio.result;wrapMode:Text.WrapAnywhere;maximumLineCount:4;elide:Text.ElideMiddle}
            CodeText{text:root.resultInfo;color:root.dim;Layout.fillWidth:true}
            RowLayout{
                Btn{objectName:"resultPlay";text:"Play";glyph:"play";primary:true;Layout.fillWidth:true;onClicked:studio.showOutput(true)}
                Btn{objectName:"resultFolder";text:"Show in folder";glyph:"folder";Layout.fillWidth:true;onClicked:studio.showOutput(false)}
            }
            RowLayout{
                Btn{text:"Save as…";Layout.fillWidth:true;onClicked:movieDialog.open()}
                Btn{text:"Back to editor";glyph:"edit";Layout.fillWidth:true;onClicked:resultSheet.close()}
            }
        }
    }
    Popup{
        id:toast;objectName:"ordinaryToast";parent:Overlay.overlay;z:200
        x:(root.width-width)/2;y:root.height-height-26
        width:Math.min(root.width-56,590)
        padding:14
        closePolicy:Popup.CloseOnEscape|Popup.CloseOnPressOutside
        background:Rectangle{color:root.errorMessage?"#322321":"#212322";radius:10;border.color:root.errorMessage?"#774f48":"#40413d"}
        contentItem:RowLayout{
            Txt{font.pixelSize:18;text:root.errorMessage?"!":"i";color:root.errorMessage?"#e89784":root.valueInk}
            Txt{text:root.lastMessage;wrapMode:Text.Wrap;Layout.fillWidth:true;elide:Text.ElideNone}
            Btn{glyph:"close";flatLook:true;implicitHeight:24;onClicked:toast.close()}
        }
    }
    Timer{id:hideToast;interval:root.errorMessage?9500:5600;onTriggered:toast.close()}
}
