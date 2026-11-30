#ifndef CINEMATICAFINAL_H
#define CINEMATICAFINAL_H

#include <QElapsedTimer>
#include <QFont>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QWidget>
#include <vector>

class QKeyEvent;
class QPainter;
class QPaintEvent;
class QTimer;

class CinematicaFinal : public QWidget
{
    Q_OBJECT

public:
    explicit CinematicaFinal(QWidget *parent = nullptr);

    void iniciar();
    void detener();
    bool estaActiva() const;

signals:

    void iniciada();
    void escenaCambiada(int indiceEscena);
    void finalizada();

protected:
    void paintEvent(QPaintEvent *evento) override;
    void keyPressEvent(QKeyEvent *evento) override;

private slots:
    void actualizar();

private:
    struct Escena
    {
        QString ruta;
        QString texto;
        double duracion;
        QPointF focoInicial;
        QPointF focoFinal;
        double zoomInicial;
        double zoomFinal;
        QPixmap imagen;
        std::vector<QString> lineas;
        int totalCaracteres = 0;
    };

    enum class Fase
    {
        Escenas,
        PantallaFinal,
        Terminada
    };

    void cargarRecursos();
    void prepararLineas(Escena &escena) const;
    void comenzarEscena(int indice);
    void pedirAvance();
    void irAPantallaFinal();
    void terminar();

    QRectF regionVisible(const Escena &escena) const;
    void dibujarEscena(QPainter &pintor) const;
    void dibujarDialogo(QPainter &pintor) const;
    void dibujarPantallaFinal(QPainter &pintor) const;

    std::vector<Escena> escenas;
    bool recursosCargados;
    QPixmap vineta;

    QTimer *temporizador;
    QElapsedTimer reloj;

    Fase fase;
    int indiceEscena;
    double tiempoEscena;
    double caracteresVisibles;
    double tiempoTextoCompleto;
    bool saliendo;
    double tiempoSalida;
    double tiempoFinal;

    QFont fuenteTexto;
    QFont fuenteNombre;
    QFont fuenteAyuda;
};

#endif
