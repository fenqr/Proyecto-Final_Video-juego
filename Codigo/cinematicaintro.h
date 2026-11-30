#ifndef CINEMATICAINTRO_H
#define CINEMATICAINTRO_H

#include <QElapsedTimer>
#include <QFont>
#include <QPixmap>
#include <QRectF>
#include <QString>
#include <QWidget>
#include <vector>

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QTimer;

class CinematicaIntro : public QWidget
{
    Q_OBJECT

public:
    explicit CinematicaIntro(QWidget *parent = nullptr);

    void iniciar();

signals:
    void terminada();

protected:
    void paintEvent(QPaintEvent *evento) override;
    void keyPressEvent(QKeyEvent *evento) override;
    void mouseMoveEvent(QMouseEvent *evento) override;
    void mouseReleaseEvent(QMouseEvent *evento) override;

private slots:
    void actualizar();

private:
    struct Parlamento
    {
        int escena;
        bool narrador;
        QString texto;
    };

    static QPixmap cargar(const QString &ruta);
    QPointF aLogico(const QPointF &punto) const;
    QRectF areaTexto(bool narrador) const;
    QRectF cajaDialogo(bool narrador) const;
    std::vector<QString> partirLineas(const QString &texto, double ancho) const;
    void continuar();
    void omitir();
    void terminar();
    void dibujarImagenAjustada(QPainter &pintor, const QPixmap &imagen, const QRectF &area) const;

    std::vector<QPixmap> escenas;
    QPixmap cuadroRobin;
    QPixmap cuadroNarrador;
    QPixmap continuarNormal;
    QPixmap continuarSeleccionado;
    QPixmap omitirNormal;
    QPixmap omitirSeleccionado;
    std::vector<Parlamento> parlamentos;
    QFont fuente;

    QTimer *temporizador;
    QElapsedTimer reloj;
    int indice;
    double caracteres;
    double tiempoEscena;
    double tiempoSalida;
    bool saliendo;
    bool activa;
    int botonSobre;
};

#endif
