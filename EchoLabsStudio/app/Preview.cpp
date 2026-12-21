#include "app/Studio.h"
#include <QPainter>

// Only the newest requested preview frame is kept. Export never uses this queue.
Preview::Preview(QQuickItem *parent):QQuickPaintedItem(parent) {
    setAntialiasing(true);setOpaquePainting(true);
    worker=std::jthread([this](std::stop_token token){
        cls::Scene scene;
        while(!token.stop_requested()){
            cls::Project p;int ms;quint64 seq;
            {
                std::unique_lock lock(mutex);
                cv.wait(lock,[&]{return token.stop_requested()||pending;});
                if(token.stop_requested())break;
                p=latest;ms=target;pending=false;seq=generation;
            }
            auto rows=cls::layout(p);
            QImage frame=scene.frame(p,rows,ms,720);
            QMetaObject::invokeMethod(this,[this,seq,ms,frame=std::move(frame)]{
                if(generation!=seq)return;
                displayedMs=ms;displayed=seq;image=frame;update();
            },Qt::QueuedConnection);
        }
    });
}
Preview::~Preview(){
    {std::lock_guard guard(mutex);worker.request_stop();}cv.notify_one();if(worker.joinable())worker.join();
}
void Preview::attach(Studio *s){
    studio=s;
    connect(s,&Studio::tick,this,[this]{schedule(false);});
    connect(s,&Studio::changed,this,[this]{schedule(true);});
    schedule(true);
}
void Preview::schedule(bool changed){
    std::lock_guard guard(mutex);
    if(changed){latest=studio->project();++generation;}
    target=studio->position();pending=true;cv.notify_one();
}
void Preview::paint(QPainter *painter) {
    painter->setRenderHint(QPainter::SmoothPixmapTransform,true);
    if(image.isNull())painter->fillRect(boundingRect(),QColor("#09070c"));
    else painter->drawImage(boundingRect(),image);
}
