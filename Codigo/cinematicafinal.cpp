#include "cinematicafinal.h"

#include <QColor>
#include <QFontMetricsF>
#include <QImage>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>
#include <QStringList>
#include <QTimer>
#include <QtMath>
#include <algorithm>

namespace
{
// Lienzo lógico
constexpr double ANCHO = 960.0;
constexpr double ALTO = 640.0;
constexpr int INTERVALO_MS = 16;

// Las ilustraciones (2048 x 1373) se reducen una vez a este ancho: basta para
// el acercamiento máximo (1,25 x 960 = 1200 px) y el dibujo es más ligero.
constexpr int ANCHO_TRABAJO = 1300;

// Ritmo
constexpr double CARACTERES_POR_SEGUNDO = 38.0;
constexpr double LECTURA_MINIMA = 2.8;     // s con el texto completo antes de avanzar solo
constexpr double FUNDIDO_ENTRADA = 0.9;    // s
constexpr double FUNDIDO_SALIDA = 0.7;     // s
constexpr double EXTRA_MOVIMIENTO = 2.0;   // la cámara sigue moviéndose mientras se lee

// Pantalla de FIN (segundos desde que empieza)
constexpr double APARICION_TITULO = 0.6;
constexpr double APARICION_ROBIN = 1.4;
constexpr double APARICION_SUBTITULO = 2.0;
constexpr double APARICION_FIN = 2.6;
constexpr double DURACION_APARICION = 1.0;
constexpr double INICIO_SALIDA_FINAL = 8.4;  // ~5 s con todo el texto visible
constexpr double DURACION_SALIDA_FINAL = 1.0;

// Cuadro de diálogo
const QRectF CUADRO_DIALOGO(40.0, 492.0, 880.0, 124.0);
const QRectF PLACA_NOMBRE(66.0, 474.0, 156.0, 32.0);
constexpr double MARGEN_TEXTO = 30.0;
constexpr double INTERLINEADO = 28.0;

// Paleta
const QColor DORADO(214, 178, 96);
const QColor DORADO_CLARO(245, 214, 140);
const QColor VIOLETA(128, 84, 170);
const QColor CREMA(246, 234, 206);
const QColor FONDO_DIALOGO(14, 11, 22, 210);

double suavizar(double t)
{
    t = qBound(0.0, t, 1.0);
    return t * t * (3.0 - 2.0 * t);   // arranca y frena con suavidad
}

double interpolar(double a, double b, double t)
{
    return a + (b - a) * t;
}

QColor conAlfa(QColor color, double opacidad)
{
    color.setAlphaF(qBound(0.0, color.alphaF() * opacidad, 1.0));
    return color;
}
}

CinematicaFinal::CinematicaFinal(QWidget *parent)
    : QWidget(parent),
      recursosCargados(false),
      temporizador(new QTimer(this)),
      fase(Fase::Terminada),
      indiceEscena(0),
      tiempoEscena(0.0),
      caracteresVisibles(0.0),
      tiempoTextoCompleto(-1.0),
      saliendo(false),
      tiempoSalida(0.0),
      tiempoFinal(0.0)
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);   // pinta todo el fondo cada vez
    hide();

    temporizador->setTimerType(Qt::PreciseTimer);
    connect(temporizador, &QTimer::timeout, this, &CinematicaFinal::actualizar);

    // Tipografía serif para un tono elegante y arqueológico.
    fuenteTexto = QFont("Georgia");
    fuenteTexto.setStyleHint(QFont::Serif);
    fuenteTexto.setPixelSize(20);

    fuenteNombre = QFont("Georgia");
    fuenteNombre.setStyleHint(QFont::Serif);
    fuenteNombre.setPixelSize(15);
    fuenteNombre.setBold(true);
    fuenteNombre.setLetterSpacing(QFont::AbsoluteSpacing, 3.0);

    fuenteAyuda = QFont("Georgia");
    fuenteAyuda.setStyleHint(QFont::Serif);
    fuenteAyuda.setPixelSize(12);
    fuenteAyuda.setItalic(true);

    // Escenas: texto, duración orientativa y movimiento de cámara.
    // Los focos se eligieron sobre cada ilustración (fracciones de la imagen).
    escenas = {
        // 1. El descubrimiento: acercamiento casi imperceptible.
        {":/recursos/interfaz/cinematicas/final/escena_01.png",
         "Así que esto era lo que protegían...",
         5.0, QPointF(0.50, 0.50), QPointF(0.51, 0.51), 1.0, 1.04, QPixmap(), {}, 0},
        // 2. La revelación: acercamiento casi imperceptible hacia el mural.
        {":/recursos/interfaz/cinematicas/final/escena_02.png",
         "No eran simples símbolos. Eran la manera en que este pueblo comprendía su mundo.",
         7.0, QPointF(0.50, 0.50), QPointF(0.51, 0.49), 1.0, 1.03, QPixmap(), {}, 0},
        // 3. La memoria de Teyuna: panorámica lenta de izquierda a derecha.
        {":/recursos/interfaz/cinematicas/final/escena_03.png",
         "Aquí existieron personas que construyeron, soñaron y dejaron su conocimiento "
         "para quienes vendrían después.",
         8.0, QPointF(0.30, 0.50), QPointF(0.70, 0.50), 1.2, 1.2, QPixmap(), {}, 0},
        // 4. La reflexión: acercamiento casi imperceptible hacia Robin.
        {":/recursos/interfaz/cinematicas/final/escena_04.png",
         "El verdadero tesoro nunca estuvo hecho de oro. Siempre fue la historia que se "
         "negaba a desaparecer.",
         8.0, QPointF(0.50, 0.50), QPointF(0.49, 0.49), 1.0, 1.04, QPixmap(), {}, 0},
        // 5. El legado: alejamiento desde Robin hasta todo el paisaje.
        {":/recursos/interfaz/cinematicas/final/escena_05.png",
         "Mientras alguien recuerde, ninguna historia estará verdaderamente perdida.",
         8.0, QPointF(0.35, 0.55), QPointF(0.50, 0.50), 1.25, 1.0, QPixmap(), {}, 0},
    };
}

// ===========================================================================
// Control
// ===========================================================================

void CinematicaFinal::iniciar()
{
    if (!recursosCargados)
        cargarRecursos();

    fase = Fase::Escenas;
    comenzarEscena(0);

    show();
    raise();
    setFocus();
    reloj.start();
    temporizador->start(INTERVALO_MS);   // un único temporizador, reutilizado
    emit iniciada();
}

void CinematicaFinal::detener()
{
    temporizador->stop();
    fase = Fase::Terminada;
    hide();
}

bool CinematicaFinal::estaActiva() const
{
    return fase != Fase::Terminada;
}

void CinematicaFinal::cargarRecursos()
{
    for (Escena &escena : escenas)
    {
        QImage imagen(escena.ruta);
        if (imagen.isNull())
        {
            // Sin la ilustración la escena se ve en negro, pero no se detiene el juego.
            qWarning("CinematicaFinal: no se pudo cargar %s", qPrintable(escena.ruta));
            imagen = QImage(ANCHO_TRABAJO, int(ANCHO_TRABAJO / 1.5), QImage::Format_RGB32);
            imagen.fill(Qt::black);
        }
        else if (imagen.width() > ANCHO_TRABAJO)
        {
            imagen = imagen.scaledToWidth(ANCHO_TRABAJO, Qt::SmoothTransformation);
        }
        escena.imagen = QPixmap::fromImage(imagen);
        prepararLineas(escena);
    }

    // Viñeta: bordes oscurecidos, centro limpio.
    vineta = QPixmap(int(ANCHO), int(ALTO));
    vineta.fill(Qt::transparent);
    QPainter pintor(&vineta);
    QRadialGradient gradiente(QPointF(ANCHO / 2.0, ALTO / 2.0), ANCHO * 0.68);
    gradiente.setColorAt(0.0, QColor(0, 0, 0, 0));
    gradiente.setColorAt(0.62, QColor(0, 0, 0, 0));
    gradiente.setColorAt(1.0, QColor(0, 0, 0, 170));
    pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), gradiente);
    pintor.end();

    recursosCargados = true;
}

void CinematicaFinal::prepararLineas(Escena &escena) const
{
    // El texto se parte en líneas una sola vez, con el texto completo: así las
    // palabras no saltan de línea mientras aparecen letra a letra.
    const QFontMetricsF medidas(fuenteTexto);
    const double anchoMaximo = CUADRO_DIALOGO.width() - 2.0 * MARGEN_TEXTO;

    escena.lineas.clear();
    QString linea;
    for (const QString &palabra : escena.texto.split(' ', Qt::SkipEmptyParts))
    {
        const QString prueba = linea.isEmpty() ? palabra : linea + ' ' + palabra;
        if (!linea.isEmpty() && medidas.horizontalAdvance(prueba) > anchoMaximo)
        {
            escena.lineas.push_back(linea);
            linea = palabra;
        }
        else
        {
            linea = prueba;
        }
    }
    if (!linea.isEmpty())
        escena.lineas.push_back(linea);

    escena.totalCaracteres = 0;
    for (const QString &l : escena.lineas)
        escena.totalCaracteres += int(l.size());
}

void CinematicaFinal::comenzarEscena(int indice)
{
    indiceEscena = indice;
    tiempoEscena = 0.0;
    caracteresVisibles = 0.0;
    tiempoTextoCompleto = -1.0;
    saliendo = false;
    tiempoSalida = 0.0;
    emit escenaCambiada(indice);
}

void CinematicaFinal::pedirAvance()
{
    if (!saliendo)
    {
        saliendo = true;
        tiempoSalida = 0.0;
    }
}

void CinematicaFinal::irAPantallaFinal()
{
    fase = Fase::PantallaFinal;
    tiempoFinal = 0.0;
    update();
}

void CinematicaFinal::terminar()
{
    temporizador->stop();
    fase = Fase::Terminada;
    hide();
    emit finalizada();
}

void CinematicaFinal::keyPressEvent(QKeyEvent *evento)
{
    if (evento->isAutoRepeat() || fase == Fase::Terminada)
    {
        evento->accept();
        return;
    }

    if (evento->key() == Qt::Key_Escape)
    {
        // Primero se omiten las escenas; en la pantalla de FIN, se termina.
        if (fase == Fase::Escenas)
            irAPantallaFinal();
        else
            terminar();
    }
    else if (evento->key() == Qt::Key_Space && fase == Fase::Escenas && !saliendo)
    {
        const Escena &escena = escenas[std::size_t(indiceEscena)];
        if (caracteresVisibles < escena.totalCaracteres)
            caracteresVisibles = escena.totalCaracteres;   // completa el texto
        else
            pedirAvance();                                 // siguiente escena
    }
    evento->accept();   // ninguna tecla llega al juego durante la cinemática
}

void CinematicaFinal::actualizar()
{
    const double dt = std::min(0.05, reloj.restart() / 1000.0);

    if (fase == Fase::Escenas)
    {
        const Escena &escena = escenas[std::size_t(indiceEscena)];
        tiempoEscena += dt;

        // El texto empieza cuando la imagen ya casi apareció.
        if (tiempoEscena > FUNDIDO_ENTRADA * 0.6)
            caracteresVisibles = std::min<double>(escena.totalCaracteres,
                                                  caracteresVisibles + CARACTERES_POR_SEGUNDO * dt);

        if (caracteresVisibles >= escena.totalCaracteres)
            tiempoTextoCompleto = tiempoTextoCompleto < 0.0 ? 0.0 : tiempoTextoCompleto + dt;

        // Avance automático: duración orientativa cumplida y tiempo para leer.
        if (!saliendo && tiempoEscena >= escena.duracion && tiempoTextoCompleto >= LECTURA_MINIMA)
            pedirAvance();

        if (saliendo)
        {
            tiempoSalida += dt;
            if (tiempoSalida >= FUNDIDO_SALIDA)
            {
                if (indiceEscena + 1 < int(escenas.size()))
                    comenzarEscena(indiceEscena + 1);
                else
                    irAPantallaFinal();
            }
        }
    }
    else if (fase == Fase::PantallaFinal)
    {
        tiempoFinal += dt;
        if (tiempoFinal >= INICIO_SALIDA_FINAL + DURACION_SALIDA_FINAL)
        {
            terminar();
            return;
        }
    }

    update();
}

// ===========================================================================
// Dibujo
// ===========================================================================

QRectF CinematicaFinal::regionVisible(const Escena &escena) const
{
    // Parte de la ilustración que ocupa la pantalla (siempre con proporción
    // 3:2, así que la imagen nunca se deforma).
    const double anchoImagen = escena.imagen.width();
    const double altoImagen = escena.imagen.height();
    const double proporcion = ANCHO / ALTO;

    double anchoBase = anchoImagen;
    double altoBase = anchoImagen / proporcion;
    if (altoBase > altoImagen)
    {
        altoBase = altoImagen;
        anchoBase = altoImagen * proporcion;
    }

    const double progreso = suavizar(tiempoEscena / (escena.duracion + EXTRA_MOVIMIENTO));
    const double zoom = std::max(1.0, interpolar(escena.zoomInicial, escena.zoomFinal, progreso));
    const double ancho = anchoBase / zoom;
    const double alto = altoBase / zoom;

    // Centro de la cámara, limitado para no mostrar nunca bordes vacíos.
    double centroX = interpolar(escena.focoInicial.x(), escena.focoFinal.x(), progreso) * anchoImagen;
    double centroY = interpolar(escena.focoInicial.y(), escena.focoFinal.y(), progreso) * altoImagen;
    centroX = qBound(ancho / 2.0, centroX, anchoImagen - ancho / 2.0);
    centroY = qBound(alto / 2.0, centroY, altoImagen - alto / 2.0);

    return QRectF(centroX - ancho / 2.0, centroY - alto / 2.0, ancho, alto);
}

void CinematicaFinal::paintEvent(QPaintEvent *)
{
    QPainter pintor(this);
    pintor.fillRect(rect(), Qt::black);
    pintor.setRenderHint(QPainter::SmoothPixmapTransform);
    pintor.setRenderHint(QPainter::Antialiasing);
    pintor.setRenderHint(QPainter::TextAntialiasing);

    // Lienzo lógico de 960 x 640 escalado a la ventana (bandas negras si sobra).
    const double escala = std::min(width() / ANCHO, height() / ALTO);
    pintor.translate((width() - ANCHO * escala) / 2.0, (height() - ALTO * escala) / 2.0);
    pintor.scale(escala, escala);
    pintor.setClipRect(QRectF(0.0, 0.0, ANCHO, ALTO));

    if (fase == Fase::Escenas)
        dibujarEscena(pintor);
    else if (fase == Fase::PantallaFinal)
        dibujarPantallaFinal(pintor);
}

void CinematicaFinal::dibujarEscena(QPainter &pintor) const
{
    const Escena &escena = escenas[std::size_t(indiceEscena)];

    pintor.drawPixmap(QRectF(0.0, 0.0, ANCHO, ALTO), escena.imagen, regionVisible(escena));
    pintor.drawPixmap(0, 0, vineta);

    dibujarDialogo(pintor);

    // Fundidos: entrada desde negro y salida hacia negro.
    double negro = 1.0 - std::min(1.0, tiempoEscena / FUNDIDO_ENTRADA);
    if (saliendo)
        negro = std::max(negro, std::min(1.0, tiempoSalida / FUNDIDO_SALIDA));
    if (negro > 0.0)
        pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), QColor(0, 0, 0, int(255 * negro)));
}

void CinematicaFinal::dibujarDialogo(QPainter &pintor) const
{
    const Escena &escena = escenas[std::size_t(indiceEscena)];

    // Cuadro inferior oscuro y semitransparente, borde dorado y filete violeta.
    pintor.setPen(QPen(DORADO, 2.0));
    pintor.setBrush(FONDO_DIALOGO);
    pintor.drawRoundedRect(CUADRO_DIALOGO, 10.0, 10.0);
    pintor.setPen(QPen(conAlfa(VIOLETA, 0.85), 1.2));
    pintor.setBrush(Qt::NoBrush);
    pintor.drawRoundedRect(CUADRO_DIALOGO.adjusted(5.0, 5.0, -5.0, -5.0), 7.0, 7.0);

    // Pequeños rombos dorados en las esquinas superiores.
    for (double x : {CUADRO_DIALOGO.left() + 18.0, CUADRO_DIALOGO.right() - 18.0})
    {
        QPainterPath rombo;
        const double y = CUADRO_DIALOGO.top();
        rombo.moveTo(x, y - 5.0);
        rombo.lineTo(x + 5.0, y);
        rombo.lineTo(x, y + 5.0);
        rombo.lineTo(x - 5.0, y);
        rombo.closeSubpath();
        pintor.fillPath(rombo, DORADO_CLARO);
    }

    // Placa con el nombre.
    pintor.setPen(QPen(DORADO, 1.5));
    pintor.setBrush(QColor(42, 24, 62, 235));
    pintor.drawRoundedRect(PLACA_NOMBRE, 6.0, 6.0);
    pintor.setFont(fuenteNombre);
    pintor.setPen(DORADO_CLARO);
    pintor.drawText(PLACA_NOMBRE, Qt::AlignCenter, "NICO ROBIN");

    // Texto con efecto máquina de escribir (líneas precalculadas).
    pintor.setFont(fuenteTexto);
    pintor.setPen(CREMA);
    int restantes = int(caracteresVisibles);
    double y = CUADRO_DIALOGO.top() + 46.0;
    for (const QString &linea : escena.lineas)
    {
        if (restantes <= 0)
            break;
        pintor.drawText(QPointF(CUADRO_DIALOGO.left() + MARGEN_TEXTO, y), linea.left(restantes));
        restantes -= int(linea.size());
        y += INTERLINEADO;
    }

    // Indicador de continuar (parpadea cuando el texto está completo).
    if (tiempoTextoCompleto >= 0.0 && int(tiempoTextoCompleto * 2.0) % 2 == 0)
    {
        QPainterPath flecha;
        const QPointF punta(CUADRO_DIALOGO.right() - 26.0, CUADRO_DIALOGO.bottom() - 16.0);
        flecha.moveTo(punta);
        flecha.lineTo(punta.x() - 7.0, punta.y() - 9.0);
        flecha.lineTo(punta.x() + 7.0, punta.y() - 9.0);
        flecha.closeSubpath();
        pintor.fillPath(flecha, DORADO_CLARO);
    }

    // Instrucciones discretas.
    pintor.setFont(fuenteAyuda);
    pintor.setPen(QColor(230, 215, 185, 150));
    pintor.drawText(QRectF(0.0, ALTO - 22.0, ANCHO - 46.0, 18.0), Qt::AlignRight | Qt::AlignVCenter,
                    "Espacio: continuar    Esc: omitir");
}

void CinematicaFinal::dibujarPantallaFinal(QPainter &pintor) const
{
    pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), Qt::black);

    // Brillo dorado muy tenue detrás del título.
    QRadialGradient halo(QPointF(ANCHO / 2.0, ALTO / 2.0), 340.0);
    halo.setColorAt(0.0, QColor(120, 90, 30, 70));
    halo.setColorAt(1.0, QColor(0, 0, 0, 0));
    pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), halo);

    auto opacidad = [this](double inicio) {
        return suavizar((tiempoFinal - inicio) / DURACION_APARICION);
    };
    auto texto = [&pintor](const QString &contenido, const QFont &fuente, const QColor &color,
                           double centroY) {
        pintor.setFont(fuente);
        pintor.setPen(color);
        pintor.drawText(QRectF(0.0, centroY - 40.0, ANCHO, 80.0), Qt::AlignCenter, contenido);
    };

    QFont titulo("Georgia");
    titulo.setStyleHint(QFont::Serif);
    titulo.setPixelSize(22);
    titulo.setLetterSpacing(QFont::AbsoluteSpacing, 8.0);
    texto("AVENTURA COMPLETADA", titulo, conAlfa(CREMA, opacidad(APARICION_TITULO)), 210.0);

    // Ornamento: dos líneas doradas con un rombo en el centro.
    const double ornamento = opacidad(APARICION_ROBIN);
    if (ornamento > 0.0)
    {
        const double anchoLinea = 150.0 * ornamento;
        pintor.setPen(QPen(conAlfa(DORADO, ornamento), 1.5));
        pintor.drawLine(QPointF(ANCHO / 2.0 - 16.0 - anchoLinea, 252.0), QPointF(ANCHO / 2.0 - 16.0, 252.0));
        pintor.drawLine(QPointF(ANCHO / 2.0 + 16.0, 252.0), QPointF(ANCHO / 2.0 + 16.0 + anchoLinea, 252.0));
        QPainterPath rombo;
        rombo.moveTo(ANCHO / 2.0, 245.0);
        rombo.lineTo(ANCHO / 2.0 + 7.0, 252.0);
        rombo.lineTo(ANCHO / 2.0, 259.0);
        rombo.lineTo(ANCHO / 2.0 - 7.0, 252.0);
        rombo.closeSubpath();
        pintor.fillPath(rombo, conAlfa(DORADO_CLARO, ornamento));
    }

    QFont nombre("Georgia");
    nombre.setStyleHint(QFont::Serif);
    nombre.setPixelSize(64);
    nombre.setBold(true);
    nombre.setLetterSpacing(QFont::AbsoluteSpacing, 14.0);
    texto("ROBIN", nombre, conAlfa(DORADO_CLARO, opacidad(APARICION_ROBIN)), 310.0);

    QFont subtitulo("Georgia");
    subtitulo.setStyleHint(QFont::Serif);
    subtitulo.setPixelSize(26);
    subtitulo.setItalic(true);
    texto("El misterio de Teyuna", subtitulo, conAlfa(CREMA, opacidad(APARICION_SUBTITULO)), 372.0);

    QFont fin("Georgia");
    fin.setStyleHint(QFont::Serif);
    fin.setPixelSize(30);
    fin.setLetterSpacing(QFont::AbsoluteSpacing, 10.0);
    texto("FIN", fin, conAlfa(DORADO, opacidad(APARICION_FIN)), 470.0);

    // Fundido de salida.
    const double salida = suavizar((tiempoFinal - INICIO_SALIDA_FINAL) / DURACION_SALIDA_FINAL);
    if (salida > 0.0)
        pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), QColor(0, 0, 0, int(255 * salida)));
}
