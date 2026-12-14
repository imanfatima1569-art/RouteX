#include "MapWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QtMath>

static const double LOGICAL_W = 1000.0;
static const double LOGICAL_H = 600.0;

MapWidget::MapWidget(QWidget* parent)
    : QWidget(parent), graph(nullptr), roads(nullptr), startV(-1), endV(-1) {
    setMinimumSize(520, 340);
}

void MapWidget::setData(const Graph* g, const DoublyLinkedList<Road>* r) {
    graph = g;
    roads = r;
    update();
}

QPointF MapWidget::toScreen(int v) const {
    double mx = 40, my = 30;
    double sx = (width()  - 2 * mx) / LOGICAL_W;
    double sy = (height() - 2 * my) / LOGICAL_H;
    return QPointF(mx + graph->x(v) * sx, my + graph->y(v) * sy);
}

bool MapWidget::onRoute(int a, int b) const {
    if (!route.found) return false;
    for (int i = 0; i + 1 < route.len; ++i) {
        int p = route.nodes[i], q = route.nodes[i + 1];
        if ((p == a && q == b) || (p == b && q == a)) return true;
    }
    return false;
}

void MapWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(245, 247, 250));
    if (!graph || !roads) return;

    // ---- roads ----
    for (auto* n = roads->headNode(); n; n = n->next) {
        const Road& r = n->data;
        QPointF A = toScreen(r.a), B = toScreen(r.b);
        QColor col;
        double w = 4;
        Qt::PenStyle st = Qt::SolidLine;
        if (r.status == ROAD_OPEN)           col = QColor(120, 170, 120);
        else if (r.status == ROAD_CONGESTED) { col = QColor(240, 150, 20); w = 5; }
        else                                  { col = QColor(210, 50, 50); st = Qt::DashLine; }
        p.setPen(QPen(col, w, st, Qt::RoundCap));
        p.drawLine(A, B);

        if (onRoute(r.a, r.b)) {
            QColor rc = route.emergency ? QColor(150, 40, 200) : QColor(30, 100, 230);
            p.setPen(QPen(rc, 8, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(A, B);
        }

        // label
        QPointF mid = (A + B) / 2.0;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 230));
        p.drawRoundedRect(QRectF(mid.x() - 15, mid.y() - 9, 30, 18), 5, 5);
        p.setPen(r.status == ROAD_BLOCKED ? QColor(200, 30, 30) : QColor(50, 50, 50));
        QFont f = font(); f.setPointSize(8); f.setBold(true); p.setFont(f);
        p.drawText(QRectF(mid.x() - 15, mid.y() - 9, 30, 18), Qt::AlignCenter,
                   r.status == ROAD_BLOCKED ? QString("X") : QString::number(r.dist));
    }

    // ---- intersections ----
    QFont nf = font(); nf.setPointSize(9); nf.setBold(true);
    for (int v = 0; v < graph->vertexCount(); ++v) {
        QPointF c = toScreen(v);
        QColor fill(255, 255, 255);
        QColor edge(60, 60, 80);
        double rad = 13;
        if (v == startV) { fill = QColor(60, 190, 90);  rad = 16; }
        if (v == endV)   { fill = QColor(235, 80, 80);  rad = 16; }
        p.setPen(QPen(edge, 2));
        p.setBrush(fill);
        p.drawEllipse(c, rad, rad);
        p.setFont(nf);
        p.setPen(QColor(20, 20, 40));
        p.drawText(QRectF(c.x() - 70, c.y() + rad + 1, 140, 16), Qt::AlignCenter, graph->name(v));
        if (v == startV || v == endV) {
            p.setPen(Qt::white);
            p.drawText(QRectF(c.x() - 12, c.y() - 9, 24, 18), Qt::AlignCenter, v == startV ? "S" : "D");
        }
    }

    // ---- legend ----
    p.setFont(QFont(font().family(), 8));
    int lx = 10, ly = height() - 16;
    p.setPen(QPen(QColor(120, 170, 120), 4)); p.drawLine(lx, ly, lx + 22, ly);
    p.setPen(Qt::black); p.drawText(lx + 26, ly + 4, "Open");
    p.setPen(QPen(QColor(240, 150, 20), 5)); p.drawLine(lx + 70, ly, lx + 92, ly);
    p.setPen(Qt::black); p.drawText(lx + 96, ly + 4, "Congested");
    p.setPen(QPen(QColor(210, 50, 50), 4, Qt::DashLine)); p.drawLine(lx + 170, ly, lx + 192, ly);
    p.setPen(Qt::black); p.drawText(lx + 196, ly + 4, "Blocked");
    p.setPen(QPen(QColor(30, 100, 230), 6)); p.drawLine(lx + 255, ly, lx + 277, ly);
    p.setPen(Qt::black); p.drawText(lx + 281, ly + 4, "Route");
    p.setPen(QPen(QColor(150, 40, 200), 6)); p.drawLine(lx + 325, ly, lx + 347, ly);
    p.setPen(Qt::black); p.drawText(lx + 351, ly + 4, "Emergency route");
    p.setPen(QColor(90, 90, 90));
    p.drawText(QRect(0, 4, width() - 8, 14), Qt::AlignRight,
               "Left-click node: Start | Right-click node: Destination | Click road: cycle Open/Congested/Blocked");
}

void MapWidget::mousePressEvent(QMouseEvent* e) {
    if (!graph || !roads) return;
    #if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
    QPointF pos = e->position();
#else
    QPointF pos = e->localPos();
#endif

    // nodes first
    for (int v = 0; v < graph->vertexCount(); ++v) {
        QPointF c = toScreen(v);
        if (QLineF(c, pos).length() <= 18) {
            emit nodeClicked(v, e->button() == Qt::LeftButton);
            return;
        }
    }
    if (e->button() != Qt::LeftButton) return;

    // then roads (distance from point to segment)
    for (auto* n = roads->headNode(); n; n = n->next) {
        QPointF A = toScreen(n->data.a), B = toScreen(n->data.b);
        QPointF AB = B - A, AP = pos - A;
        double len2 = AB.x() * AB.x() + AB.y() * AB.y();
        double t = len2 > 0 ? (AP.x() * AB.x() + AP.y() * AB.y()) / len2 : 0;
        t = qBound(0.0, t, 1.0);
        QPointF proj = A + AB * t;
        if (QLineF(proj, pos).length() <= 8) {
            emit roadClicked(n->data.a, n->data.b);
            return;
        }
    }
}
