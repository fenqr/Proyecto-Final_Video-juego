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

// Cinemática final: cinco ilustraciones con movimientos de cámara lentos,
// fundidos, diálogo con efecto máquina de escribir y pantalla de "FIN".
//
// Es un widget independiente (no depende de los niveles ni de Juego): se
// coloca encima de la vista del juego, se dibuja con QPainter en una
// resolución lógica de 960 x 640 y escala ese lienzo a la ventana sin
// deformarlo. Puede reproducirse varias veces (iniciar() reinicia todo).
//
// Controles: Espacio completa el texto y, si ya está completo, pasa a la
// siguiente escena. Escape omite las escenas y va a la pantalla de FIN
// (un segundo Escape termina). Las escenas avanzan solas tras dar tiempo
// para leer.
class CinematicaFinal : public QWidget
{
    Q_OBJECT

public:
    explicit CinematicaFinal(QWidget *parent = nullptr);

    void iniciar();          // empieza desde la primera escena
    void detener();          // se detiene sin emitir finalizada()
    bool estaActiva() const;

signals:
    // Música ambiental: quien gestione el audio puede conectarse aquí
    // (por ejemplo, un QMediaPlayer) sin que esta clase dependa de él.
    void iniciada();
    void escenaCambiada(int indiceEscena);   // 0..4
    void finalizada();                       // después de la pantalla de FIN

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
        double duracion;          // s orientativos de la escena
        QPointF focoInicial;      // centro de la cámara (0..1 de la imagen)
        QPointF focoFinal;
        double zoomInicial;       // 1 = la imagen llena la pantalla
        double zoomFinal;
        QPixmap imagen;           // ya reducida a un tamaño manejable
        std::vector<QString> lineas;   // texto partido para el cuadro de diálogo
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
    void pedirAvance();            // fundido de salida y luego la siguiente escena
    void irAPantallaFinal();
    void terminar();

    QRectF regionVisible(const Escena &escena) const;
    void dibujarEscena(QPainter &pintor) const;
    void dibujarDialogo(QPainter &pintor) const;
    void dibujarPantallaFinal(QPainter &pintor) const;

    std::vector<Escena> escenas;
    bool recursosCargados;
    QPixmap vineta;               // oscurece los bordes (ambiente de misterio)

    QTimer *temporizador;         // hijo del widget: Qt lo libera
    QElapsedTimer reloj;

    Fase fase;
    int indiceEscena;
    double tiempoEscena;          // s desde que empezó la escena
    double caracteresVisibles;
    double tiempoTextoCompleto;   // s desde que el texto terminó de aparecer (< 0: aún no)
    bool saliendo;                // fundido de salida en curso
    double tiempoSalida;
    double tiempoFinal;           // s en la pantalla de FIN

    QFont fuenteTexto;
    QFont fuenteNombre;
    QFont fuenteAyuda;
};

#endif // CINEMATICAFINAL_H
