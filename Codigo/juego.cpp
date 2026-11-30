#include "juego.h"
#include "nivel1.h"
#include "nivel2.h"

#include <QColor>
#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPainter>
#include <QTimer>
#include <exception>

namespace
{
constexpr int INTERVALO_MS = 16;     // ~60 actualizaciones por segundo
constexpr double DT_MAXIMO = 0.05;   // evita saltos si la ventana se bloquea
}

Juego::Juego(Dificultad dificultad, QWidget *parent)
    : QMainWindow(parent),
      escena(nullptr),
      vista(nullptr),
      temporizador(nullptr),
      dificultad(dificultad),
      nivelActual(nullptr),
      finalNotificado(false),
      pausado(false)
{
    escena = new QGraphicsScene(this);
    escena->setSceneRect(0, 0, 960, 640);
    escena->setBackgroundBrush(QColor(35, 55, 40));

    vista = new QGraphicsView(escena, this);
    setCentralWidget(vista);

    vista->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    vista->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    vista->setRenderHint(QPainter::SmoothPixmapTransform);

    // La vista no toma el foco: las teclas llegan directamente a Juego.
    vista->setFocusPolicy(Qt::NoFocus);
    setFocusPolicy(Qt::StrongFocus);

    const char *const nombres[] = {"Fácil", "Normal", "Difícil"};
    setWindowTitle(QString("Robin - El misterio de Teyuna (%1)").arg(nombres[int(dificultad)]));
    resize(980, 660);

    // Creación del nivel. Si un recurso esencial falla, se libera el nivel
    // y la excepción continúa hacia main.
    nivelActual = new Nivel1(escena, dificultad);
    try
    {
        nivelActual->inicializar();
    }
    catch (...)
    {
        delete nivelActual;
        nivelActual = nullptr;
        throw;
    }

    sincronizarCamara();

    // Ciclo de actualización
    temporizador = new QTimer(this);
    temporizador->setTimerType(Qt::PreciseTimer);
    connect(temporizador, &QTimer::timeout, this, &Juego::actualizar);
    connect(this, &Juego::nivelFinalizado, this, &Juego::alFinalizarNivel);

    reloj.start();
    temporizador->start(INTERVALO_MS);

    setFocus();
}

Juego::~Juego()
{
    // Se detiene el ciclo antes de liberar el nivel. La escena, la vista y el
    // temporizador son hijos de Juego y Qt los libera después.
    if (temporizador != nullptr)
        temporizador->stop();

    delete nivelActual;
    nivelActual = nullptr;
}

void Juego::actualizar()
{
    // Tiempo real transcurrido desde la última actualización, en segundos.
    double dt = reloj.restart() / 1000.0;
    if (dt > DT_MAXIMO)
        dt = DT_MAXIMO;

    if (nivelActual == nullptr || pausado)
        return;

    nivelActual->actualizar(dt, teclas);
    sincronizarCamara();

    // Fin del nivel: se avisa una sola vez mediante la señal.
    if (!finalNotificado && nivelActual->haFinalizado())
    {
        finalNotificado = true;
        emit nivelFinalizado(nivelActual->numeroNivel());
    }
}

void Juego::alFinalizarNivel(int numeroNivel)
{
    // Tras el fundido del nivel 1 comienza el nivel 2 (con la memoria del guardián).
    if (numeroNivel == 1)
    {
        cargarNivel2();
        return;
    }

    // Nivel 2 completado (vestigio recogido y pantalla en negro).
    // PUNTO DE INTEGRACIÓN: aquí (o conectándose a la señal nivelFinalizado)
    // se reproduce la cinemática final.
    setWindowTitle(windowTitle() + QString(" — Nivel %1 completado").arg(numeroNivel));
}

void Juego::establecerPausa(bool activa)
{
    if (nivelActual == nullptr || pausado == activa)
        return;

    pausado = activa;
    nivelActual->mostrarPausa(pausado);
    reiniciarTeclas();
    reloj.restart();   // al reanudar no se acumula el tiempo en pausa
    emit pausaCambiada(pausado);
}

bool Juego::estaPausado() const
{
    return pausado;
}

void Juego::cargarNivel2()
{
    // Antes de destruir el nivel 1 se guarda lo que aprendió su guardián.
    if (const Nivel1 *nivel1 = dynamic_cast<const Nivel1 *>(nivelActual))
        historialGuardian = nivel1->obtenerHistorialGuardian();

    // El nivel anterior retira y libera todos sus ítems de la escena.
    delete nivelActual;
    nivelActual = nullptr;
    pausado = false;

    Nivel *nuevo = new Nivel2(escena, dificultad, historialGuardian);
    try
    {
        nuevo->inicializar();
    }
    catch (const std::exception &error)
    {
        delete nuevo;
        if (temporizador != nullptr)
            temporizador->stop();
        QMessageBox::critical(this, "Error al cargar el nivel 2", QString::fromUtf8(error.what()));
        close();
        return;
    }

    nivelActual = nuevo;
    finalNotificado = false;
    reiniciarTeclas();
    sincronizarCamara();
    reloj.restart();
}

void Juego::sincronizarCamara()
{
    if (nivelActual == nullptr)
        return;

    // En el nivel 1 el área es todo el mapa (960 x 640) y no cambia.
    const QRectF area = nivelActual->obtenerAreaCamara();
    if (vista->sceneRect() != area)
        vista->setSceneRect(area);
}

void Juego::keyPressEvent(QKeyEvent *evento)
{
    // La repetición automática del sistema no aporta nada: el estado ya
    // permanece activo mientras la tecla siga presionada.
    if (evento->isAutoRepeat())
    {
        evento->accept();
        return;
    }

    // Escape: pausa / reanuda.
    if (evento->key() == Qt::Key_Escape)
    {
        establecerPausa(!pausado);
        evento->accept();
        return;
    }

    // En pausa solo se registra el estado de las teclas de movimiento.
    if (pausado)
    {
        procesarTecla(evento->key(), true);
        evento->accept();
        return;
    }

    // F1: muestra u oculta las colisiones (modo depuración).
    if (evento->key() == Qt::Key_F1)
    {
        if (nivelActual != nullptr)
            nivelActual->alternarDepuracion();
        evento->accept();
        return;
    }

    // F2: ATAJO TEMPORAL DE PRUEBA. Salta directamente al nivel 2 para
    // ajustar sus físicas. Se quitará cuando estén los menús.
    if (evento->key() == Qt::Key_F2)
    {
        if (nivelActual == nullptr || nivelActual->numeroNivel() != 2)
            cargarNivel2();
        evento->accept();
        return;
    }

    // E: interactuar (leer, activar, continuar diálogo).
    // J: ataque básico. K: Hana Hana no Mi.
    if (evento->key() == Qt::Key_E || evento->key() == Qt::Key_J || evento->key() == Qt::Key_K)
    {
        if (nivelActual != nullptr)
        {
            Accion accion = Accion::Interactuar;
            if (evento->key() == Qt::Key_J)
                accion = Accion::Atacar;
            else if (evento->key() == Qt::Key_K)
                accion = Accion::HanaHana;
            nivelActual->procesarAccion(accion);
        }
        evento->accept();
        return;
    }

    if (procesarTecla(evento->key(), true))
        evento->accept();
    else
        QMainWindow::keyPressEvent(evento);
}

void Juego::keyReleaseEvent(QKeyEvent *evento)
{
    if (evento->isAutoRepeat())
    {
        evento->accept();
        return;
    }

    if (procesarTecla(evento->key(), false))
        evento->accept();
    else
        QMainWindow::keyReleaseEvent(evento);
}

void Juego::focusOutEvent(QFocusEvent *evento)
{
    reiniciarTeclas();
    QMainWindow::focusOutEvent(evento);
}

void Juego::changeEvent(QEvent *evento)
{
    // Si la ventana deja de estar activa, no llegará la liberación de teclas.
    if (evento->type() == QEvent::ActivationChange && !isActiveWindow())
        reiniciarTeclas();

    QMainWindow::changeEvent(evento);
}

bool Juego::procesarTecla(int tecla, bool presionada)
{
    switch (tecla)
    {
    case Qt::Key_W:
        teclas.arriba = presionada;
        return true;
    case Qt::Key_S:
        teclas.abajo = presionada;
        return true;
    case Qt::Key_A:
        teclas.izquierda = presionada;
        return true;
    case Qt::Key_D:
        teclas.derecha = presionada;
        return true;
    case Qt::Key_Space:
        teclas.saltar = presionada;   // solo lo usa el nivel 2
        return true;
    default:
        return false;
    }
}

void Juego::reiniciarTeclas()
{
    teclas = EstadoTeclado();
}
