#pragma once
#include "Backend.h"
#include <QQuickPaintedItem>
#include <QImage>

namespace asr {
class Panel : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend* host READ host WRITE setHost NOTIFY hostChanged)
    Q_PROPERTY(QString hint READ hint NOTIFY hintChanged)
    Q_PROPERTY(bool labels READ labels WRITE setLabels NOTIFY labelsChanged)
public:
    explicit Panel(QQuickItem *parent=nullptr);
    Backend *host() const {return b;}
    void setHost(Backend *value);
    QString hint() const {return hoverText;}
    bool labels() const {return keyLabels;}
    void setLabels(bool v) {keyLabels=v;emit labelsChanged();update();}
    void paint(QPainter *p) override;
signals:
    void hostChanged();
    void hintChanged();
    void labelsChanged();
protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseUngrabEvent() override;
    void hoverMoveEvent(QHoverEvent *) override;
    void hoverLeaveEvent(QHoverEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void touchEvent(QTouchEvent *) override;
    void touchUngrabEvent() override;
private:
    struct Keycap { int id; QRectF rect; QString above,below,tip; };
    QVector<Keycap> caps;
    QHash<int,QRectF> sliders;
    QHash<int,int> pressed;
    QHash<int,float> pressure;
    Backend *b=nullptr;
    QImage shell;
    int hover=-1;
    bool keyLabels=false;
    QString hoverText;
    QTimer repeat;
    QPointF toPanel(QPointF p) const;
    int hit(QPointF p) const;
    void down(int source,QPointF p,bool shift,float force=0);
    void move(int source,QPointF p,float force=0);
    void up(int source);
    void background(QPainter &);
    void keyboard(QPainter &);
    void button(QPainter &,const Keycap &);
    void display(QPainter &);
    void controls(QPainter &);
};
}
