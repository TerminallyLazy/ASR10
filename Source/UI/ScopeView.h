#pragma once
#include "Backend.h"
#include <QQuickPaintedItem>
namespace asr {
class ScopeView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend* host READ host WRITE setHost NOTIFY hostChanged)
    Q_PROPERTY(int kind READ kind WRITE setKind NOTIFY kindChanged)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY accentChanged)
public:
    explicit ScopeView(QQuickItem *parent=nullptr);
    Backend *host() const { return b; }
    void setHost(Backend *next);
    int kind() const { return view; }
    void setKind(int v) {view=v;emit kindChanged();update();}
    QColor accent() const { return cyan; }
    void setAccent(QColor c) {cyan=c;emit accentChanged();update();}
    void paint(QPainter *) override;
signals:
    void hostChanged();
    void kindChanged();
    void accentChanged();
protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseUngrabEvent() override;
    void wheelEvent(QWheelEvent *) override;
private:
    int frameAt(qreal x) const;
    int tickAt(qreal x,bool snap=true) const;
    int keyAt(qreal y) const;
    QRectF noteRect(const Event &e) const;
    int findEvent(QPointF p) const;
    void drawWave(QPainter &);
    void drawSequence(QPainter &);
    void drawEnv(QPainter &);
    Backend *b=nullptr;
    int view=0,anchor=0,drag=-1;
    QColor cyan{"#63dadd"};
    Event original;
};
}
