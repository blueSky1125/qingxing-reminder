#include "platform/AppIcon.h"

#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>
#include <QString>

namespace reminder::platform {

// 应用 logo：使用 exe 同目录的 app.png（用户提供的 PNG，build 时自动复制）
// 三处共用：主窗口顶部 logo / 应用窗口图标 / 托盘图标。
QPixmap makeAppIcon(int size) {
    // 1) 优先加载 exe 同目录的 app.png（release build 已自动 copy）
    static const QStringList kPngPaths = {
        QStringLiteral("app.png"),                          // cwd / exe 同目录
        QStringLiteral(":/icons/app.png"),                  // Qt 资源（备用）
    };
    for (const auto& path : kPngPaths) {
        if (QFile::exists(path)) {
            QImage src(path);
            if (!src.isNull()) {
                return QPixmap::fromImage(src.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            }
        }
    }

    // 2) 手绘 3D 黄色铃铛
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal s = size;
    const QRectF bounds(0, 0, s, s);

    // ---- 两侧声波（最底层） ----
    {
        QPen wavePen(QColor(252, 165, 165, 180));
        wavePen.setWidthF(qMax(1.5, s * 0.05));
        wavePen.setCapStyle(Qt::RoundCap);
        p.setPen(wavePen);
    }
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(s * 0.02, s * 0.32, s * 0.20, s * 0.36), 70 * 16, 40 * 16);
    p.drawArc(QRectF(s * 0.78, s * 0.32, s * 0.20, s * 0.36), 70 * 16, 40 * 16);

    // ---- 1. 阴影（铃铛主体下方，让它"立体"） ----
    QPainterPath bodyPath;
    bodyPath.moveTo(s * 0.25, s * 0.68);
    bodyPath.lineTo(s * 0.25, s * 0.40);
    bodyPath.arcTo(QRectF(s * 0.25, s * 0.20, s * 0.50, s * 0.40), 180, 180);
    bodyPath.lineTo(s * 0.75, s * 0.68);
    bodyPath.closeSubpath();
    {
        QRadialGradient shadow(s * 0.40, s * 0.55, s * 0.55);
        shadow.setColorAt(0, QColor(140, 70, 10, 110));
        shadow.setColorAt(1, QColor(0, 0, 0, 0));
        p.fillPath(bodyPath, shadow);
    }

    // ---- 2. 主体（U 形 + 圆顶）：渐变黄 ----
    {
        QLinearGradient bodyGrad(s * 0.50, s * 0.20, s * 0.50, s * 0.70);
        bodyGrad.setColorAt(0.0, QColor(255, 240, 130));   // 顶部最亮
        bodyGrad.setColorAt(0.4, QColor(252, 211, 50));    // 亮金
        bodyGrad.setColorAt(1.0, QColor(217, 145, 25));    // 深金
        QPen bodyPen(QColor(146, 64, 14));
        bodyPen.setWidthF(qMax(1.5, s * 0.04));
        bodyPen.setJoinStyle(Qt::RoundJoin);
        p.setPen(bodyPen);
        p.setBrush(bodyGrad);
        p.drawPath(bodyPath);
    }

    // ---- 3. 高光（左上小椭圆） ----
    {
        QRadialGradient hl(s * 0.36, s * 0.34, s * 0.10);
        hl.setColorAt(0, QColor(255, 252, 220, 200));
        hl.setColorAt(1, QColor(255, 252, 220, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(hl);
        p.drawEllipse(QRectF(s * 0.28, s * 0.28, s * 0.18, s * 0.22));
    }

    // ---- 4. 顶部圆环（挂钩） ----
    {
        QPen ringPen(QColor(146, 64, 14));
        ringPen.setWidthF(qMax(2.0, s * 0.05));
        ringPen.setCapStyle(Qt::RoundCap);
        p.setPen(ringPen);
    }
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QRectF(s * 0.42, s * 0.05, s * 0.16, s * 0.16));

    // ---- 5. 铃舌（深红） ----
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(146, 64, 14));
    p.drawRect(QRectF(s * 0.48, s * 0.68, s * 0.04, s * 0.06));
    p.setBrush(QColor(200, 40, 40));
    p.drawEllipse(QRectF(s * 0.42, s * 0.76, s * 0.16, s * 0.16));

    // ---- 6. 底边（深色实线，"开口"感） ----
    {
        QPen bottomPen(QColor(146, 64, 14));
        bottomPen.setWidthF(qMax(2.0, s * 0.06));
        bottomPen.setCapStyle(Qt::RoundCap);
        p.setPen(bottomPen);
    }
    p.drawLine(QPointF(s * 0.25, s * 0.68), QPointF(s * 0.75, s * 0.68));

    p.end();
    return pix;
}

HICON makeAppHIcon(int size) {
    QPixmap pix = makeAppIcon(size);
    return pix.toImage().toHICON();
}

}  // namespace reminder::platform
