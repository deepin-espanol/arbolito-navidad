#include "postcard.h"
#include "season.h"
#include "treewidget.h"

#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>

QImage Postcard::render(const TreeSettings &settings, const QDateTime &when, int width)
{
    TreeSettings s = settings;
    s.scale = 100;
    s.opacity = 100;

    const int W = width, H = width * 5 / 4;
    QImage img(W, H, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double k = W / 1200.0;

    // Cielo de noche
    QLinearGradient sky(0, 0, 0, H);
    sky.setColorAt(0, QColor("#0b1f3d"));
    sky.setColorAt(0.6, QColor("#1f4f86"));
    sky.setColorAt(1, QColor("#3f74b0"));
    p.fillRect(img.rect(), sky);
    QRadialGradient glow(QPointF(W * 0.5, H * 0.42), W * 0.55);
    glow.setColorAt(0, QColor(255, 236, 180, 60));
    glow.setColorAt(1, QColor(255, 236, 180, 0));
    p.fillRect(img.rect(), glow);

    // Estrellas (siempre las mismas: la postal no cambia al volver a guardarla)
    QRandomGenerator rng(2412);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 160; ++i) {
        const QPointF pt(rng.bounded(W), rng.bounded(int(H * 0.55)));
        const double r = (0.6 + rng.generateDouble() * 1.6) * k;
        p.setBrush(QColor(255, 255, 255, 60 + rng.bounded(170)));
        p.drawEllipse(pt, r, r);
    }
    // Luna
    const QPointF moon(W * 0.84, H * 0.11);
    QRadialGradient mg(moon, 120 * k);
    mg.setColorAt(0, QColor(255, 250, 225, 90));
    mg.setColorAt(1, QColor(255, 250, 225, 0));
    p.setBrush(mg);
    p.drawEllipse(moon, 120 * k, 120 * k);
    p.setBrush(QColor("#fdf6dc"));
    p.drawEllipse(moon, 46 * k, 46 * k);
    p.setBrush(QColor(220, 210, 180, 90));
    p.drawEllipse(moon + QPointF(-14, 8) * k, 9 * k, 9 * k);
    p.drawEllipse(moon + QPointF(12, -12) * k, 6 * k, 6 * k);

    // Colinas nevadas
    auto hill = [&](double y, double amp, double phase, const QColor &top, const QColor &bottom) {
        QPainterPath path;
        path.moveTo(0, H);
        path.lineTo(0, y);
        for (int x = 0; x <= W; x += 20)
            path.lineTo(x, y - amp * std::sin(x / double(W) * 3.1 + phase) - amp * 0.4 * std::sin(x / double(W) * 7.3 + phase));
        path.lineTo(W, H);
        path.closeSubpath();
        QLinearGradient g(0, y - amp, 0, H);
        g.setColorAt(0, top);
        g.setColorAt(1, bottom);
        p.setBrush(g);
        p.drawPath(path);
    };
    hill(H * 0.74, 40 * k, 0.4, QColor("#c9dcf0"), QColor("#9fbbe0"));
    hill(H * 0.82, 26 * k, 2.1, QColor("#ffffff"), QColor("#d5e4f5"));

    // El arbolito
    TreeScene probe;
    probe.setSettings(s);
    const double treeH = probe.baseHeight();
    const double sc = qMin(H * 0.86 / treeH, W * 0.9 / TreeScene::kWidth);
    p.save();
    p.translate((W - TreeScene::kWidth * sc) / 2, H * 0.95 - treeH * sc);
    p.scale(sc, sc);
    TreeScene::renderStill(p, s, when);
    p.restore();

    // Copos delante
    for (int i = 0; i < 140; ++i) {
        const QPointF pt(rng.bounded(W), rng.bounded(H));
        const double r = (1.0 + rng.generateDouble() * 3.0) * k;
        p.setBrush(QColor(255, 255, 255, 110 + rng.bounded(120)));
        p.drawEllipse(pt, r, r);
    }

    // Firma
    QFont f = p.font();
    f.setPixelSize(int(18 * k));
    p.setFont(f);
    p.setPen(QColor(40, 70, 110, 200));
    p.drawText(QRectF(0, H - 34 * k, W - 20 * k, 28 * k), Qt::AlignRight | Qt::AlignVCenter,
               QCoreApplication::translate("Postcard", "Arbolito de Navidad · Deepin en Español"));
    p.end();
    return img;
}

bool Postcard::save(const TreeSettings &s, const QString &path)
{
    return render(s, Season::now()).save(path, "PNG");
}
