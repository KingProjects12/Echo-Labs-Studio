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
    color: "#09090b"
    font.family: Qt.platform.os === "windows" ? "Segoe UI" : "DejaVu Sans"
    font.pixelSize: 13
    palette.window: "#101012"
    palette.button: "#1c1c21"
    palette.text: "#f2f2f4"
    palette.windowText: "#f2f2f4"
    palette.buttonText: "#f2f2f4"
    palette.highlight: "#8b5cf6"
    palette.highlightedText: "#ffffff"
    palette.base: "#17171a"
    palette.placeholderText: "#868691"

    readonly property var d: studio.info
    readonly property var videoAccents: ({"coal":"#f2c683","graphite":"#76d8f9","wine":"#ff94af","violet":"#c3a0ff","blood":"#ff3155","lagoon":"#53f2cd","ember":"#ff9851","cobalt":"#829fff","rose":"#ff8dea","lime":"#c0ef54"})
    readonly property color videoAccent:videoAccents[d.style.palette]||"#f2c683"
    readonly property var videoBases: ({"coal":"#101113","graphite":"#18232f","wine":"#30111f","violet":"#211638","blood":"#12050d","lagoon":"#082729","ember":"#32190b","cobalt":"#0d1644","rose":"#341131","lime":"#1a250b"})
    readonly property color fg: "#f2f2f4"
    readonly property color dim: "#a1a1ad"
    readonly property color faint: "#737381"
    readonly property color edge: "#252529"
    readonly property color card: "#17171a"
    readonly property color violet: "#8b5cf6"
    readonly property color lilac: "#bca0ff"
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
        else if (target!=="") studio.openLocal(target)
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
        function onUpdateAvailable(version){updateSheet.releaseVersion=version;updateSheet.open()}
        function onFinished(details) {root.resultInfo=details;resultSheet.open()}
        function onNoVoice(message) {root.reason=message;voiceSheet.open()}
        function onNeedAudio(name) {root.reason=name;relinkSheet.open()}
        function onTaskChanged() {
            if(studio.busy)workSheet.open()
            else workSheet.close()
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
    component Pane: Rectangle {radius:15;color:"#101012";border.color:root.edge;border.width:1}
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
        property color ink:primary?"white":selected?root.lilac:root.fg
        padding:10;leftPadding:text?13:8;rightPadding:leftPadding
        implicitHeight:38
        implicitWidth: Math.max(34,btnContent.implicitWidth+leftPadding+rightPadding)
        opacity:enabled?1:.38
        hoverEnabled:true
        font.pixelSize:13
        focusPolicy: Qt.TabFocus
        background:Rectangle{
            radius:9
            color:b.primary?(b.down?"#7040d5":b.hovered?"#a17cfa":"#8b5cf6"):
                b.selected?"#29203e":b.down?"#292930":b.hovered?"#222228":b.flatLook?"transparent":"#19191e"
            border.color:b.visualFocus?"#c4adff":b.selected?"#503b79":b.primary||b.flatLook?"transparent":"#2e2e35"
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
        selectionColor:root.violet
        placeholderTextColor:root.faint
        font.pixelSize:13
        padding:10
        background:Rectangle {color:"#19191e";border.color:box.activeFocus?root.violet:"#2c2c33";radius:8}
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
            border.color:check.checked?root.violet:"#484850"
            color:check.checked?root.violet:root.card
            Glyph{anchors.fill:parent;anchors.margins:1;visible:check.checked;icon:"check";ink:"white"}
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
        background:Rectangle{radius:18;color:"#141418";border.color:"#36363f"}
        Overlay.modal: Rectangle {color:"#ad040408"}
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
            CodeText{text:String(meter.reading).replace("-","−")+meter.units;color:root.lilac}
        }
        Slider{
            id:s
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
                width:s.availableWidth;height:4;radius:2;color:"#303039"
                Rectangle{width:parent.width*s.visualPosition;height:4;radius:2;color:root.violet}
            }
            handle:Rectangle {
                x:s.leftPadding+s.visualPosition*(s.availableWidth-width)
                y:s.topPadding+s.availableHeight/2-height/2
                width:14;height:14;radius:7
                color:s.pressed?"white":"#d5c4ff"
                border.color:s.hovered?"#fff":"#a47cff"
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
            color:pick.hovered?"#222228":root.card;radius:8
            border.color:pick.visualFocus||pick.popup.visible?root.violet:"#303038"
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
            background:Rectangle{color:entry.highlighted?"#322749":"#19191e";radius:6}
            contentItem:RowLayout{
                spacing:8
                Rectangle{
                    visible:pick.swatch;implicitWidth:15;implicitHeight:15;radius:5
                    color:pick.swatch?root.videoAccents[pick.ids[entry.index]]:root.violet
                }
                Txt{Layout.fillWidth:true;Layout.minimumWidth:0;text:entry.modelData;font.pixelSize:13;fontSizeMode:Text.HorizontalFit;minimumPixelSize:11;elide:Text.ElideNone}
                Glyph{visible:entry.index===pick.currentIndex;icon:"check";ink:root.lilac;width:15;height:15}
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
            background:Rectangle{color:"#19191e";border.color:"#3c3c48";radius:8}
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
        background:Rectangle{color:root.card;radius:8;border.color:lang.activeFocus?root.violet:"#2c2c33"}
        indicator:Glyph{icon:"down";width:14;height:14;ink:root.dim;anchors.right:parent.right;anchors.verticalCenter:parent.verticalCenter;anchors.rightMargin:7}
        delegate:ItemDelegate {
            required property int index
            required property string modelData
            width:lang.width;height:32
            highlighted:lang.highlightedIndex===index
            contentItem:Txt{text:modelData;font.pixelSize:12}
            background:Rectangle{color:parent.highlighted?"#34264f":"#1c1c22"}
        }
    }

    ColumnLayout {
        anchors.fill:parent;spacing:0
        Rectangle{
            Layout.fillWidth:true
            Layout.preferredHeight:root.shortWindow?60:72
            color:"#101012"
            Rectangle{anchors.bottom:parent.bottom;width:parent.width;height:1;color:root.edge}
            RowLayout{
                anchors.fill:parent;anchors.leftMargin:root.compact?14:22;anchors.rightMargin:anchors.leftMargin;spacing:10
                Image{source:"qrc:/assets/studio.png";sourceSize.width:80;sourceSize.height:80;Layout.preferredWidth:36;Layout.preferredHeight:36;Layout.maximumHeight:36;Layout.maximumWidth:36;smooth:true}
                Head{text:"Echo Labs Studio";font.pixelSize:root.compact?14:18;font.letterSpacing:-.5;Layout.rightMargin:root.compact?0:8}
                Rectangle{implicitWidth:1;implicitHeight:25;color:"#303036";visible:!root.compact}
                Btn{glyph:"folder";text:root.compact?"":"Project";hint:"Open a project or track  ·  Ctrl+O";flatLook:true;onClicked:openDialog.open()}
                Btn{glyph:"save";hint:"Save project  ·  Ctrl+S";enabled:root.d.loaded;onClicked:root.saveFile(false,false);flatLook:true}
                Item{Layout.fillWidth:true;Layout.minimumWidth:0;Layout.preferredWidth:70}
                Rectangle{
                    visible:root.d.loaded;Layout.fillWidth:true;Layout.preferredWidth:330;Layout.maximumWidth:390;Layout.minimumWidth:0
                    implicitHeight:40;radius:9
                    color:metadataArea.containsMouse?"#222228":"#17171a";clip:true
                    RowLayout{
                        anchors.fill:parent;anchors.leftMargin:11;anchors.rightMargin:11;spacing:10
                        Glyph{icon:"music";ink:root.lilac;implicitWidth:16;implicitHeight:16}
                        Txt{text:root.d.title+(root.d.artist!==""?"  ·  "+root.d.artist:"");Layout.fillWidth:true;Layout.minimumWidth:0;horizontalAlignment:Text.AlignHCenter}
                        Glyph{icon:"edit";ink:root.dim;implicitWidth:14;implicitHeight:14}
                    }
                    MouseArea{id:metadataArea;anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.PointingHandCursor;onClicked:{nameField.text=root.d.title;artistField.text=root.d.artist;metadata.open()}}
                }
                Item{Layout.fillWidth:true;Layout.minimumWidth:0;Layout.preferredWidth:70}
                Btn{glyph:"plus";text:"New track";onClicked:trackDialog.open()}
                Btn{
                    objectName:"createButton";primary:true;glyph:"spark";text:"Create"
                    Layout.preferredWidth:root.compact?115:139
                    implicitHeight:40
                    onClicked:{if(!root.d.loaded)trackDialog.open();else {root.contentItem.forceActiveFocus();studio.create()}}
                }
                Btn{glyph:"dots";flatLook:true;hint:"Files and settings";onClicked:options.open()}
            }
        }
        RowLayout{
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
                                    Txt{visible:root.d.detected!=="";color:root.lilac;text:root.d.detected.toUpperCase();font.pixelSize:11}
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
                                            color:highlighted?"#261e39":rowMouse.containsMouse?"#202025":"#17171a"
                                            border.color:highlighted?"#6548a0":"transparent"
                                            MouseArea{id:rowMouse;anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.PointingHandCursor;onClicked:root.openEditor(row.index)}
                                            RowLayout{
                                                anchors.fill:parent;anchors.leftMargin:9;anchors.rightMargin:5;spacing:5
                                                CodeText{
                                                    font.pixelSize:11;color:row.highlighted?root.lilac:root.dim;Layout.rightMargin:4
                                                    text:row.modelData.when.slice(0,-1)
                                                    MouseArea{anchors.fill:parent;anchors.margins:-3;cursorShape:Qt.PointingHandCursor;onClicked:studio.seek(row.modelData.begin-root.d.start)}
                                                }
                                                ColumnLayout{
                                                    Layout.fillWidth:true;Layout.minimumWidth:0;spacing:1
                                                    Txt{text:row.modelData.text;Layout.fillWidth:true;Layout.minimumWidth:0;font.weight:row.highlighted?Font.DemiBold:Font.Normal}
                                                    Txt{
                                                        visible:text!=="";Layout.fillWidth:true;Layout.minimumWidth:0
                                                        text:(row.modelData.review?"! Review  ":"")+(row.modelData.approx?"≈ Word timing":"")
                                                        color:row.modelData.review?"#efb576":root.faint;font.pixelSize:10
                                                    }
                                                }
                                                Btn{
                                                    flatLook:true;glyph:studio.playing?"mark":row.modelData.locked?"lock":"edit"
                                                    ink:row.modelData.locked?root.lilac:root.dim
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
                color:"#0e0e11";clip:true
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
                            color:"#09070c"
                            clip:true
                            ScenePreview {objectName:"preview";anchors.fill:parent;visible:root.d.loaded}
                            Rectangle{
                                anchors.fill:parent
                                visible:!root.d.loaded
                                gradient:Gradient{
                                    GradientStop{position:0;color:"#100d17"}
                                    GradientStop{position:.52;color:"#191128"}
                                    GradientStop{position:1;color:"#0b0910"}
                                }
                                Canvas{
                                    anchors.fill:parent
                                    onWidthChanged:requestPaint()
                                    onHeightChanged:requestPaint()
                                    onPaint:{
                                        let c=getContext("2d");c.reset()
                                        c.fillStyle="#36284f"
                                        for(let i=12;i<width;i+=16)for(let j=12;j<height;j+=16)c.fillRect(i,j,1.2,1.2)
                                        let y=height*.36
                                        for(let k=-21;k<=21;++k){
                                            let h=(4+Math.pow(.5+.5*Math.cos(k*1.33),2)*42+12*Math.cos(k*.55))*Math.exp(-Math.abs(k)*.078)
                                            c.fillStyle=(Math.abs(k)<10)?"#ac84ff":"#704aba"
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
                                        primary:true;glyph:"music";text:"Choose file";implicitHeight:36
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
                                border.width:1;border.color:"#aad6cefa";color:"transparent"
                            }
                            Rectangle{anchors.fill:parent;border.color:"#302335";border.width:1;color:"transparent"}
                        }
                        Rectangle{
                            anchors.fill:parent;visible:drop.containsDrag
                            color:"#df1e1530";border.color:root.violet;radius:12
                            Head{text:"Drop your file";anchors.centerIn:parent;color:"#e3d6ff"}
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
        Rectangle{
            Layout.fillWidth:true;Layout.preferredHeight:root.shortWindow?66:86
            color:"#101012"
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
                    id: rangeBar
                    objectName: "rangeBar"
                    Layout.fillWidth:true;Layout.minimumWidth:84;Layout.preferredHeight:48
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
                                c.fillStyle=(px>=start && px<=x && root.d.loaded)?"#a781ff":"#676370"
                                c.fillRect(px,(height-h)/2,2.2,h)
                            }
                            if(root.d.loaded){
                                c.fillStyle="rgba(4,4,8,0.66)"
                                c.fillRect(rangeBar.inset,0,start-rangeBar.inset,height)
                                c.fillRect(end,0,width-rangeBar.inset-end,height)
                                c.fillStyle="#af91ff"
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
                        color:waveArea.edge===(atStart?1:2)?"#ccbaff":"#9467f5"
                        border.width:1.2;border.color:"#dbccff"
                        Accessible.role:Accessible.Slider
                        Accessible.name:atStart?"Clip start":"Clip end"
                        Accessible.description:studio.time(atStart?root.d.start:root.d.end)
                        Rectangle {
                            anchors.centerIn:parent; width:3;height:10;radius:1.5;color:"#251346"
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
    Pane{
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
                id:styleScroll;visible:!root.controlsCollapsed
                Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:0
                contentWidth:width;contentHeight:styleList.implicitHeight
                boundsBehavior:Flickable.StopAtBounds;clip:true
                ScrollBar.vertical:ScrollBar{}
                ColumnLayout{
                    id:styleList;width:styleScroll.width-7;spacing:Math.max(7,Math.min(15,Math.floor((styleScroll.height-419)/14)))
                    visible:!root.controlsCollapsed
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
                    Divider{}
                    Cap{text:root.d.style["template"]==="terminal"?"TEXT AND CURSOR":"TEXT"}
                    Meter{label:"Text size";key:"size";lower:65;upper:140}
                    Meter{visible:root.d.style["template"]==="terminal";label:"Typing speed";key:"speed";lower:50;upper:180}
                    Divider{}
                    Cap{text:"LIGHT AND MOTION"}
                    Meter{label:"Glow";key:"glow"}
                    Meter{label:"Bass response";key:"bass"}
                    Meter{label:"Camera motion";key:"motion"}
                    Meter{label:"Particles";key:"particles";upper:150;units:""}
                    Divider{}
                    Cap{text:"SAFE AREA"}
                    Meter{label:"Right margin";key:"right";lower:5;upper:30}
                    Meter{label:"Bottom margin";key:"bottom";lower:10;upper:32}
                    Check{text:"Show guides in preview";checked:root.bounds;onToggled:root.bounds=checked}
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
                visible:!root.soundCollapsed;spacing:7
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
                Layout.fillWidth:true;implicitHeight:44;color:"#19191d";radius:9
                RowLayout{
                    anchors.fill:parent;anchors.leftMargin:12;anchors.rightMargin:12;spacing:8
                    Rectangle{implicitWidth:7;implicitHeight:7;radius:4;color:root.d.model.indexOf("Whisper")===0?"#79dbbc":"#efb576"}
                    Txt{text:root.d.model;font.pixelSize:12;color:root.dim;Layout.fillWidth:true}
                    Btn{flatLook:true;glyph:"dots";hint:"Model and cache";onClicked:options.open()}
                }
            }
        }
    }
    DropArea{
        id:drop
        anchors.fill:parent;enabled:!studio.busy
        onDropped:function(e){if(e.hasUrls && e.urls.length){root.openLocal(e.urls[0]);e.acceptProposedAction()}}
    }

    FileDialog{
        options:FileDialog.DontUseNativeDialog
        id:openDialog;title:"Open a project or track"
        nameFilters:["Projects and audio (*.studio *.clsproj *.mp3 *.wav)","Projects (*.studio *.clsproj)","Music (*.mp3 *.wav)"]
        onAccepted:root.openLocal(selectedFile)
    }
    FileDialog{
        options:FileDialog.DontUseNativeDialog
        id:trackDialog;title:"Choose a track";nameFilters:["Audio (*.mp3 *.wav)"]
        onAccepted:root.openLocal(selectedFile)
    }
    FileDialog{
        options:FileDialog.DontUseNativeDialog
        id:subDialog;title:"Import subtitles";nameFilters:["Subtitles (*.srt *.lrc)"]
        onAccepted:root.openLocal(selectedFile)
    }
    FileDialog{
        options:FileDialog.DontUseNativeDialog
        id:saveDialog;title:"Save project";fileMode:FileDialog.SaveFile
        nameFilters:["Echo Labs Studio (*.studio)"];defaultSuffix:"studio"
        onAccepted:{if(studio.save(selectedFile.toString())&&root.afterSave)root.switchFile();root.afterSave=false}
        onRejected:root.afterSave=false
    }
    FileDialog{
        options:FileDialog.DontUseNativeDialog
        id:movieDialog;title:"Save a copy";fileMode:FileDialog.SaveFile
        nameFilters:["MP4 video (*.mp4)"];defaultSuffix:"mp4"
        onAccepted:studio.copyOutput(selectedFile.toString())
    }
    FileDialog{
        options:FileDialog.DontUseNativeDialog
        id:modelDialog;title:"Choose a multilingual Whisper model";nameFilters:["Whisper model (*.bin)"]
        onAccepted:studio.install(selectedFile.toString())
    }
    FileDialog{
        options:FileDialog.DontUseNativeDialog
        id:audioDialog;title:"Locate the original recording";nameFilters:["Music (*.mp3 *.wav)"]
        onAccepted:studio.relink(selectedFile.toString())
    }
    FolderDialog{
        options:FolderDialog.DontUseNativeDialog
        id:folderDialog;title:"Choose export folder"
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
    Sheet{
        id:options;size:478
        contentItem:ColumnLayout{
            spacing:14
            SheetTitle{title:"Project and settings";sheet:options}
            RowLayout{
                Layout.fillWidth:true
                Btn{text:"Open";glyph:"folder";Layout.fillWidth:true;onClicked:{options.close();openDialog.open()}}
                Btn{text:"Save as…";glyph:"save";enabled:root.d.loaded;Layout.fillWidth:true;onClicked:{options.close();root.saveFile(true,false)}}
            }
            Divider{}
            Cap{text:"EXPORT"}
            Notes{text:root.d.folder;wrapMode:Text.WrapAnywhere;maximumLineCount:3;elide:Text.ElideMiddle}
            Btn{text:"Choose folder";glyph:"folder";onClicked:{options.close();folderDialog.open()}}
            Divider{}
            Cap{text:"LOCAL TRANSCRIPTION"}
            Notes{text:root.d.model+". Multilingual Base and Small models in Q5_1 format are supported. Audio and lyrics stay on your computer."}
            RowLayout{
                Btn{text:"Import model";onClicked:{options.close();modelDialog.open()}}
                Btn{text:"Clear cache";onClicked:{studio.clearCache();options.close()}}
            }
            Btn{
                objectName:"checkUpdatesButton"
                visible:studio.updatesEnabled;enabled:studio.updatesEnabled&&!studio.checkingUpdates&&!studio.busy
                Layout.fillWidth:true
                text:studio.checkingUpdates?"Checking…":"Check for updates"
                onClicked:{options.close();studio.checkUpdates()}
            }
        }
    }
    Sheet{
        id:updateSheet;size:458
        property string releaseVersion:""
        contentItem:ColumnLayout{
            spacing:16
            SheetTitle{title:"New version available · "+updateSheet.releaseVersion;sheet:updateSheet}
            Notes{text:"Open the link in your browser and extract the ZIP manually. The current version will stay in place."}
            Btn{primary:true;Layout.fillWidth:true;text:"Download Windows x64 ZIP";onClicked:{studio.openUpdate();updateSheet.close()}}
        }
    }
    Sheet{
        id:workSheet;objectName:"workSheet";closePolicy:Popup.NoAutoClose;size:480
        contentItem:ColumnLayout{
            spacing:17
            Head{text:studio.status;Layout.fillWidth:true;font.pixelSize:15;wrapMode:Text.WordWrap}
            Rectangle{
                Layout.fillWidth:true;height:6;radius:3;color:"#312d39"
                Rectangle{height:parent.height;radius:3;width:parent.width*studio.progress/100;color:root.violet}
            }
            RowLayout{
                CodeText{text:studio.progress+"%";color:root.lilac;Layout.fillWidth:true}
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
                    background:Rectangle{color:"#1c1c22";radius:8;border.color:"#3a3645"}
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
                Btn{visible:root.editIndex>=0;flatLook:true;ink:"#ff8792";text:"Delete";onClicked:{let i=root.editIndex;editSheet.close();studio.remove(i)}}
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
                Glyph{icon:"check";ink:"#7ae3ba"}
                Txt{text:"Video, audio and sync verified";color:"#96e8c9"}
            }
            Notes{text:studio.result;wrapMode:Text.WrapAnywhere;maximumLineCount:4;elide:Text.ElideMiddle}
            CodeText{text:root.resultInfo;color:root.dim;Layout.fillWidth:true}
            RowLayout{
                Btn{text:"Play";glyph:"play";primary:true;Layout.fillWidth:true;onClicked:studio.showOutput(true)}
                Btn{text:"Show in folder";glyph:"folder";Layout.fillWidth:true;onClicked:studio.showOutput(false)}
            }
            RowLayout{
                Btn{text:"Save as…";Layout.fillWidth:true;onClicked:movieDialog.open()}
                Btn{text:"Back to editor";glyph:"edit";Layout.fillWidth:true;onClicked:resultSheet.close()}
            }
        }
    }
    Popup{
        id:toast;parent:Overlay.overlay;z:200
        x:(root.width-width)/2;y:root.height-height-26
        width:Math.min(root.width-56,590)
        padding:14
        closePolicy:Popup.CloseOnEscape|Popup.CloseOnPressOutside
        background:Rectangle{color:root.errorMessage?"#3b2028":"#262131";radius:10;border.color:root.errorMessage?"#a84d5b":"#51406a"}
        contentItem:RowLayout{
            Txt{font.pixelSize:18;text:root.errorMessage?"!":"i";color:root.errorMessage?"#ff9ba7":root.lilac}
            Txt{text:root.lastMessage;wrapMode:Text.Wrap;Layout.fillWidth:true;elide:Text.ElideNone}
            Btn{glyph:"close";flatLook:true;implicitHeight:24;onClicked:toast.close()}
        }
    }
    Timer{id:hideToast;interval:root.errorMessage?9500:5600;onTriggered:toast.close()}
}
