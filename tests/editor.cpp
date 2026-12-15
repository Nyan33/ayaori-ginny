// SPDX-License-Identifier: AGPL-3.0-only
// Test both kinds of host by loading the packaged processor and companion.
// There is no direct access to either window's C++ implementation.
#include "ay_editor_state_v1.h"
#include "module_v2.hpp"
#include <QApplication>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFileDialog>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <cstring>

using namespace verify;
static void drain(){
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}
static QByteArray bytes(QString file){
    QFile f(file);check(f.open(QIODevice::ReadOnly),"file not found");return f.readAll();
}
static QByteArray digest(QByteArray data){return QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex();}
static std::filesystem::path path(QString name){
#ifdef _WIN32
    return name.toStdWString();
#else
    return name.toStdString();
#endif
}
struct FakeStudio {
    Device synth;
    Bytes current;
    std::vector<Bytes> history;
    AyStateStampV1 stamp{57,1};
    U gesture{},playId{},playMidi{},previews{},fullEdits{};
    bool refuse=false,invalidRelease=false;
    double latestPeak=0;
    explicit FakeStudio(const AyPluginV2& a):synth(a),current(synth.save()){}
    bool publish(){
        auto changed=synth.save();
        if(changed==current)return true;
        history.push_back(current);current=std::move(changed);++stamp.revision;return true;
    }
    void undo(){
        check(!history.empty(),"empty Undo");
        synth.load(history.back());current=history.back();history.pop_back();++stamp.revision;
    }
    static int32_t read(void* ctx,U p,float* out){
        auto& self=*static_cast<FakeStudio*>(ctx);
        return self.synth.api.get(self.synth.data,p,out)==AY_OK;
    }
    static int32_t edit(void* ctx,U stage,U p,float value){
        auto& self=*static_cast<FakeStudio*>(ctx);
        if(stage==AY_EDIT_BEGIN){
            if(self.gesture || self.synth.get(p)!=value)return 0;
            self.gesture=p;return 1;
        }
        if(!p || self.gesture!=p)return 0;
        if(stage==AY_EDIT_SET)return self.synth.api.set(self.synth.data,p,value)==AY_OK;
        self.gesture=0;
        if(stage==AY_EDIT_CANCEL){self.synth.load(self.current);return 1;}
        return stage==AY_EDIT_END && self.synth.get(p)==value && self.publish();
    }
    static int32_t preview(void* ctx,U id,U midi,float velocity){
        auto& self=*static_cast<FakeStudio*>(ctx);
        if(!velocity){
            self.invalidRelease|=id!=self.playId || midi!=self.playMidi;
            self.playId=0;return 1;
        }
        if(!id || midi>127 || self.playId)return 0;
        Device copy(self.synth.api);copy.load(self.current);
        self.latestPeak=peak(copy.run(4096,{on(0,id,0,float(midi))}));
        self.playId=id;self.playMidi=midi;self.previews++;return 1;
    }
    static U snapshot(void* ctx,AyStateStampV1* key,uint8_t* out,U cap){
        auto& self=*static_cast<FakeStudio*>(ctx);
        if(!key || (!out && cap) || cap>AY_MAX_STATE || (out && cap<self.current.size()))return 0;
        if(out)std::copy(self.current.begin(),self.current.end(),out);
        *key=self.stamp;return U(self.current.size());
    }
    static int32_t apply(void* ctx,const AyStateStampV1* key,const uint8_t* expected,U n,
                        const uint8_t* next,U size){
        auto& self=*static_cast<FakeStudio*>(ctx);
        if(self.refuse || self.gesture || !key || !expected || !next || key->instance!=self.stamp.instance ||
           key->revision!=self.stamp.revision || !n || !size || size>AY_MAX_STATE || n!=self.current.size() ||
           !std::equal(self.current.begin(),self.current.end(),expected))return 0;
        Device copy(self.synth.api);
        if(copy.api.load(copy.data,next,size)!=AY_OK)return 0;
        ++self.fullEdits;self.synth.load(copy.save());return self.publish();
    }
    AyEditorHostV1 base(const QByteArray& asset){
        return {1,sizeof(AyEditorHostV1),this,read,edit,preview,nullptr,
                reinterpret_cast<const uint8_t*>(asset.constData()),U(asset.size()),0};
    }
    AyEditorStateV1 state(){return {1,sizeof(AyEditorStateV1),this,snapshot,apply};}
};
template<class T> static T* field(QWidget* w,const QString& id){
    auto* f=w->findChild<T*>(id);
    if(!f || !f->isVisible())throw std::runtime_error("missing field: "+id.toStdString());
    return f;
}
static void click(QWidget* w,QString id){
    if(qEnvironmentVariableIsSet("GINNY_DEBUG"))std::cerr<<"click "<<id.toStdString()<<std::endl;
    auto* item=field<QPushButton>(w,id);
    check(item->isEnabled(),"disabled button");
    QTest::mouseClick(item,Qt::LeftButton);drain();
}
static void select(QWidget* w,QString id,int index){
    auto* combo=field<QComboBox>(w,id);check(combo->isEnabled(),"disabled selector");
    const auto value=[&]{return id=="cartridge"?combo->currentData().toInt():combo->currentIndex();};
    while(value()!=index){
        const auto old=value();
        QTest::keyClick(combo,old<index?Qt::Key_Down:Qt::Key_Up);drain();
        combo=field<QComboBox>(w,id);check(value()!=old,"unchanged combo");
    }
}
static void capture(QWidget* w,const char* file){
    const auto out=qEnvironmentVariable("GINNY_CAPTURE_DIR");
    if(out.isEmpty())return;
    check(w->grab().save(QDir(out).filePath(file)),"capture");
}
static void exercise(FakeStudio& host,const AyEditorV1& ui,void*& handle,bool extended){
    check(handle && !ui.visible(handle) && ui.show(handle) && ui.visible(handle),"window failed");
    drain();
    QPointer<QWidget> w;
    for(auto* item:QApplication::topLevelWidgets())if(item->objectName()=="instrument")w=item;
    check(w && w->isWindow() && w->windowTitle()=="Ginny","wrong window");
    w->resize(820,774);drain();
    check(!w->findChild<QPushButton*>("importPreset"),"no private preset reader");
    click(w,"lane6");check(host.synth.get(1000)==6,"Piano Roll destination");
    click(w,"clock");select(w,"emulation",1);
    check(host.synth.get(1001)==1,"Furnace PSG selector");
    auto* keys=field<QWidget>(w,"keys");
    QTest::keyClick(keys,Qt::Key_A);check(host.playId && host.latestPeak>.005,"silent keyboard");
    click(w,"panic");check(!host.playId,"stop");
    click(w,"lane0");click(w,"operators");click(w,"operator3");
    auto* spin=field<QSpinBox>(w,"param55"); // OP3 attack
    const auto undo=host.history.size();
    QTest::keyClick(spin,Qt::Key_Down);drain();
    check(host.history.size()==undo+1 && host.synth.get(2055)==30,"OP3 envelope");
    check(spin==field<QSpinBox>(w,"param55"),"focus was discarded during edit");
    auto* uncommon=field<QSpinBox>(w,"param53"); // OP3 detune
    check(uncommon->isEnabled()==extended,"extension-only control gated incorrectly");
    if(extended){
        const auto before=host.current;
        QTest::keyClick(uncommon,Qt::Key_Up);drain();
        check(host.current!=before && host.fullEdits==1,"whole-state operator edit");
        host.undo();ui.show(handle);drain();
        check(uncommon->value()==0 && host.current==before,"operator undo");
        host.refuse=true;
        QTest::keyClick(uncommon,Qt::Key_Up);drain();
        check(host.current==before && uncommon->value()==0 && field<QLabel>(w,"editorHint")->text().contains("not applied"),
              "rejected state changed patch");
        host.refuse=false;
        QTest::keyClick(uncommon,Qt::Key_Up);drain();
        capture(w,"ginny-operators.png");
    }
    click(w,"steps");
    auto* macro=field<QWidget>(w,"macro");
    check(macro->isEnabled()==extended,"step gating");
    if(extended){
        auto previous=host.history.size();auto original=host.current;
        QTest::keyClick(macro,Qt::Key_Right);QTest::keyClick(macro,Qt::Key_Plus);drain();
        check(host.history.size()==previous+1 && host.synth.get(2120)==2 && host.current!=original,
              "length + pitch not committed together");
        QTest::keyClick(macro,Qt::Key_Plus);drain();
        check(macro==field<QWidget>(w,"macro") && host.history.size()==previous+2,"step edit focus");
        host.undo();host.undo();ui.show(handle);drain();
        check(host.current==original,"sequence Undo");
        if(qEnvironmentVariableIsSet("GINNY_DEBUG"))std::cerr<<"begin step dialog"<<std::endl;
        QTest::keyClick(macro,Qt::Key_Return);drain();
        auto* dialog=w->findChild<QInputDialog*>();check(dialog && dialog->isVisible(),"step entry dialog");
        auto old=host.current;host.stamp.revision++; // same bytes, newer revision
        dialog->setIntValue(7);dialog->accept();drain();
        check(host.current==old && host.history.size()==previous,"stale macro edit accepted");
        // A screen/DPI change while a number editor is up must not destroy
        // the transaction owner or silently stop future host updates.
        QTest::keyClick(macro,Qt::Key_Return);drain();
        QPointer<QInputDialog> entry=w->findChild<QInputDialog*>();
        check(entry && entry->isVisible(),"edit before resize");
        w->resize(445,640);drain();
        check(entry && entry->isVisible(),"resize destroyed step entry");
        entry->setIntValue(6);entry->accept();drain();
        check(host.current!=old && host.history.size()==previous+1,"step transaction lost on resize");
        host.undo();ui.show(handle);drain();check(host.current==old,"resize Undo");
        w->resize(820,774);drain();
        // Keyboard repeats can arrive before a queued Qt refresh runs.
        macro=field<QWidget>(w,"macro");
        QTest::keyClick(macro,Qt::Key_Right);
        QTest::keyClick(macro,Qt::Key_Plus);QTest::keyClick(macro,Qt::Key_Plus);drain();
        check(host.history.size()==previous+2,"rapid step edit lost");
        host.undo();host.undo();ui.show(handle);drain();
        check(host.current==old,"rapid step Undo");
        click(w,"sound");select(w,"cartridge",5);
        check(host.synth.get(1101)==5 && host.synth.get(2120)==8,"Glass arpeggio mapping");
        click(w,"steps");capture(w,"ginny-steps.png");
        click(w,"clock");capture(w,"ginny-clock.png");
    }
    click(w,"lane5");click(w,"sound");
    auto* pcm=field<QPushButton>(w,"sample");check(pcm->isEnabled()==extended,"PCM gating");
    if(extended){
        QTemporaryDir tmp;check(tmp.isValid(),"scratch");
        auto upload=[&](int size,bool change){
            QFile f(tmp.filePath("custom.pcm"));
            check(f.open(QIODevice::WriteOnly) && f.write(QByteArray(size,char(170)))==size,"write PCM");
            f.close();click(w,"sample");
            auto* dialog=w->findChild<QFileDialog*>();
            check(dialog && dialog->isVisible(),"sample chooser");
            if(change)host.stamp.revision++;
            dialog->setDirectory(tmp.path());
            QTest::qWait(55);
            auto* input=field<QLineEdit>(dialog,"fileNameEdit");
            input->setFocus();input->selectAll();QTest::keyClicks(input,"custom.pcm");drain();
            check(dialog->selectedFiles().size()==1 && QFileInfo(dialog->selectedFiles().first())==QFileInfo(f),
                  "wrong test file selected");
            if(qEnvironmentVariableIsSet("GINNY_DEBUG"))
                std::cerr<<"upload "<<size<<": "<<dialog->selectedFiles().join("|").toStdString()<<std::endl;
            static_cast<QDialog*>(dialog)->accept();drain();
            if(qEnvironmentVariableIsSet("GINNY_DEBUG"))
                std::cerr<<"bytes "<<host.current.size()<<" undo="<<host.history.size()<<" fullEdits="<<host.fullEdits<<
                    " message "<<w->findChild<QLabel*>("editorHint")->text().toStdString()<<std::endl;
        };
        const auto before=host.current;const auto count=host.history.size();
        upload(65537,false);check(host.current==before,"oversize import");
        upload(32,true);check(host.current==before,"stale import");
        upload(65536,false);
        check(host.current.size()==74496 && host.history.size()==count+1,"full PCM import");
        check(host.synth.get(1106)==0,"custom PCM retained stock name");
        host.undo();ui.show(handle);drain();check(host.current==before,"PCM undo");
    }
    for(int width:{360,440,608,620,960}) {
        w->resize(width,560);drain();
        check(w->width()==width,"window too wide");
        for(int i=0;i<10;++i){
            auto* b=field<QPushButton>(w,"lane"+QString::number(i));
            check(w->rect().contains(b->mapTo(w,b->rect().center())),"unreachable voice");
        }
        if(width==360)capture(w,extended?"ginny-compact.png":"ginny-compact-base.png");
    }
    click(w,"preview");QTest::qWait(210);
    check(host.previews>=3,"phrase didn't trigger");
    ui.close(handle);ui.close(handle);drain();
    check(!ui.visible(handle) && !host.playId && !host.invalidRelease,"preview ownership on close");
    check(ui.show(handle) && ui.visible(handle),"reopen");
    if(extended){
        click(w,"sample");check(w->findChild<QFileDialog*>()!=nullptr,"open import");
    }
    ui.destroy(handle);handle=nullptr;drain();check(!w,"companion survived destroy");
}
int main(int argc,char** argv)try{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
    check(argc==2,"pass package");
    const auto dir=QDir(QString::fromLocal8Bit(argv[1]));
    auto meta=QJsonDocument::fromJson(bytes(dir.filePath("manifest.json"))).object();
    auto side=QJsonDocument::fromJson(bytes(dir.filePath("editor.json"))).object();
    auto dsp=dir.filePath(meta.value("module").toString()),gui=dir.filePath(side.value("module").toString());
    const auto packed=bytes(dir.filePath("resources/Ginny.glb"));
    check(side.size()==9 && side.value("id")==meta.value("id") && side.value("asset")=="resources/Ginny.glb" &&
          digest(bytes(dsp))==meta.value("sha256").toString().toLatin1() &&
          side.value("processorSha256")==meta.value("sha256") &&
          digest(bytes(gui))==side.value("sha256").toString().toLatin1() &&
          digest(packed)==side.value("assetSha256").toString().toLatin1(),"sidecar mismatch");
    Library core(path(dsp));Library editor(path(gui));
    auto entry=editor.get<AyEditorEntryV1>("ayaori_editor_v1");
    auto factory=editor.get<AyCreateStateEditorV1>(AY_EDITOR_STATE_SYMBOL_V1);
    check(entry && !entry(0) && !entry(2) && entry(1) && factory,"editor symbols");
    const auto& ui=*entry(1);const auto& api=core.ginny();
    check(ui.size==sizeof(ui) && ui.abi==1 && ui.id==std::string(api.id),"editor ABI");
    for(bool extended:{false,true}){
        FakeStudio host(api);
        QByteArray asset=packed;auto base=host.base(asset);auto state=host.state();
        auto bad=state;bad.size--;
        check(!factory(&base,&bad) && !factory(&base,nullptr),"incomplete service");
        auto badBase=base;badBase.assetBytes--;
        check(!ui.create(&badBase),"truncated asset");
        auto handle=extended?factory(&base,&state):ui.create(&base);
        asset.clear();base.asset=nullptr;
        try{exercise(host,ui,handle,extended);}
        catch(const std::exception& e){
            std::cerr<<"Exercise failed: "<<e.what()<<std::endl;
            if(handle){ui.destroy(handle);drain();}
            throw;
        }
        std::cout<<(extended?"SDK 2.2 state service":"base companion")<<" passed; "<<host.previews<<" notes, "
                 <<host.fullEdits<<" state edits\n";
    }
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
