package com.wolfcore.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.view.View;

/** Small flat icons for the Appearance swatches, drawn in code on a 24 x 24 grid. */
final class Glyph extends View {
    private final String id;
    private final int color;
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint stroke = new Paint(Paint.ANTI_ALIAS_FLAG);

    Glyph(Context c, String id, int color) {
        super(c);
        this.id = id;
        this.color = color;
        fill.setStyle(Paint.Style.FILL);
        stroke.setStyle(Paint.Style.STROKE);
        stroke.setStrokeWidth(2f);
        stroke.setStrokeCap(Paint.Cap.ROUND);
        stroke.setStrokeJoin(Paint.Join.ROUND);
    }

    @Override
    protected void onDraw(Canvas c) {
        float s = Math.min(getWidth(), getHeight()) / 24f;
        c.save();
        c.translate((getWidth() - 24 * s) / 2f, (getHeight() - 24 * s) / 2f);
        c.scale(s, s);
        fill.setColor(color);
        stroke.setColor(color);
        paintGlyph(c);
        c.restore();
    }

    private void paintGlyph(Canvas c) {
        Path p = new Path();
        switch (id) {
            case "contrast":
                c.drawCircle(12, 12, 8, stroke);
                c.drawArc(new RectF(4, 4, 20, 20), -90, 180, true, fill);
                break;
            case "moon": {
                Path a = new Path(), b = new Path();
                a.addCircle(11f, 12.5f, 8f, Path.Direction.CW);
                b.addCircle(16f, 8.5f, 7f, Path.Direction.CW);
                a.op(b, Path.Op.DIFFERENCE);
                c.drawPath(a, fill);
                break;
            }
            case "sun":
                c.drawCircle(12, 12, 4, fill);
                for (int i = 0; i < 8; i++) {
                    double an = Math.PI / 4 * i;
                    c.drawLine((float) (12 + Math.cos(an) * 7), (float) (12 + Math.sin(an) * 7),
                               (float) (12 + Math.cos(an) * 10), (float) (12 + Math.sin(an) * 10), stroke);
                }
                break;
            case "auto": {
                c.drawCircle(12, 12, 9, stroke);
                fill.setTextAlign(Paint.Align.CENTER);
                fill.setTextSize(12);
                fill.setFakeBoldText(true);
                c.drawText("A", 12, 16.2f, fill);
                fill.setFakeBoldText(false);
                break;
            }
            case "bolt":
                p.moveTo(13, 2); p.lineTo(5, 13.5f); p.lineTo(11, 13.5f); p.lineTo(10, 22);
                p.lineTo(19, 10); p.lineTo(12.8f, 10); p.close();
                c.drawPath(p, fill);
                break;
            case "cloud":
                c.drawCircle(8.5f, 14, 3.6f, fill);
                c.drawCircle(13, 11, 5, fill);
                c.drawCircle(17.2f, 14.4f, 3.2f, fill);
                c.drawRoundRect(new RectF(5, 13, 20.4f, 18), 2.5f, 2.5f, fill);
                break;
            case "leaf":
                p.moveTo(5, 19);
                p.cubicTo(5, 9, 11, 5, 19, 5);
                p.cubicTo(19, 13, 15, 19, 5, 19);
                p.close();
                c.drawPath(p, fill);
                break;
            case "sparkle": {
                Path star = new Path();
                star.moveTo(10, 3); star.quadTo(10.8f, 9.2f, 17, 10);
                star.quadTo(10.8f, 10.8f, 10, 17); star.quadTo(9.2f, 10.8f, 3, 10);
                star.quadTo(9.2f, 9.2f, 10, 3); star.close();
                c.drawPath(star, fill);
                c.save(); c.translate(11.5f, 10.5f); c.scale(0.5f, 0.5f);
                c.drawPath(star, fill);
                c.restore();
                break;
            }
            case "heart":
                p.moveTo(12, 21);
                p.cubicTo(5, 15, 3, 11.5f, 3, 8.5f);
                p.cubicTo(3, 6, 5, 4, 7.5f, 4);
                p.cubicTo(9.5f, 4, 11, 5, 12, 6.5f);
                p.cubicTo(13, 5, 14.5f, 4, 16.5f, 4);
                p.cubicTo(19, 4, 21, 6, 21, 8.5f);
                p.cubicTo(21, 11.5f, 19, 15, 12, 21);
                p.close();
                c.drawPath(p, fill);
                break;
            case "drop":
                p.moveTo(12, 3);
                p.cubicTo(12, 3, 5, 11, 5, 15);
                p.cubicTo(5, 18.9f, 8.1f, 21.5f, 12, 21.5f);
                p.cubicTo(15.9f, 21.5f, 19, 18.9f, 19, 15);
                p.cubicTo(19, 11, 12, 3, 12, 3);
                p.close();
                c.drawPath(p, fill);
                break;
            case "ring":
                c.drawCircle(12, 12, 8, stroke);
                c.drawCircle(12, 12, 3.2f, fill);
                break;
            case "none":
                c.drawCircle(12, 12, 8, stroke);
                c.drawLine(6.5f, 6.5f, 17.5f, 17.5f, stroke);
                break;
            case "sunset":
                c.drawArc(new RectF(7, 9, 17, 19), 180, 180, true, fill);
                c.drawLine(3, 19.5f, 21, 19.5f, stroke);
                c.drawLine(12, 3.5f, 12, 5.5f, stroke);
                c.drawLine(5.2f, 8, 6.6f, 9.4f, stroke);
                c.drawLine(18.8f, 8, 17.4f, 9.4f, stroke);
                break;
            case "waves":
                for (float y = 8; y <= 16; y += 4) {
                    Path w = new Path();
                    w.moveTo(3, y); w.quadTo(6, y - 3, 9, y); w.quadTo(12, y + 3, 15, y); w.quadTo(18, y - 3, 21, y);
                    c.drawPath(w, stroke);
                }
                break;
            case "branch":
                c.drawCircle(7, 5.5f, 2.2f, stroke);
                c.drawCircle(7, 18.5f, 2.2f, stroke);
                c.drawCircle(17, 8.5f, 2.2f, stroke);
                c.drawLine(7, 7.7f, 7, 16.3f, stroke);
                p.moveTo(17, 10.7f); p.cubicTo(17, 14, 12, 13.5f, 7.6f, 16.4f);
                c.drawPath(p, stroke);
                break;
            case "terminal":
                c.drawRoundRect(new RectF(3, 5, 21, 19), 2.5f, 2.5f, stroke);
                p.moveTo(7, 9.5f); p.lineTo(10.5f, 12); p.lineTo(7, 14.5f);
                c.drawPath(p, stroke);
                c.drawLine(12.5f, 15, 17, 15, stroke);
                break;
            default:
                c.drawCircle(12, 12, 6, fill);
        }
    }
}
