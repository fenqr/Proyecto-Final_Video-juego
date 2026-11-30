#ifndef GESTORAUDIO_H
#define GESTORAUDIO_H

#include <QObject>
#include <QString>
#include <map>
#include <vector>

class QAudioOutput;
class QMediaPlayer;
class QSoundEffect;

class GestorAudio : public QObject
{
    Q_OBJECT

public:
    enum class Musica
    {
        Ninguna,
        Menu,
        Introduccion,
        Nivel1,
        Nivel2,
        Final
    };

    enum class Efecto
    {
        HanaHana,
        AtaqueEspecial,
        Pilar,
        Puerta,
        ErrorAcertijo
    };

    enum class Voz
    {
        Vamos, YaVeo, Oh, Sorpresa, Logro, Alivio, Emocion, Risa,
        Ataque, Dano, Salto, Muerte
    };

    static constexpr double VOLUMEN_MUSICA = 0.35;
    static constexpr double VOLUMEN_EFECTOS = 0.65;
    static constexpr double VOLUMEN_VOCES = 0.80;

    static GestorAudio *instancia();

    static void efecto(Efecto cual);
    static void voz(Voz cual);

    void reproducirMusica(Musica pista);
    void detenerMusica();
    Musica obtenerMusicaActual() const;

    void reproducirEfecto(Efecto cual);
    void reproducirVoz(Voz cual);
    void detenerEfectos();
    void detenerVoces();
    void detenerSonidosNivel();

    void pausar(bool activa);

    void establecerVolumenMusica(double volumen);
    void establecerVolumenEfectos(double volumen);
    void establecerVolumenVoces(double volumen);

public slots:

    void reproducirMusicaMenu();
    void reproducirMusicaIntroduccion();
    void reproducirMusicaFinal();

private:
    explicit GestorAudio(QObject *parent);

    QSoundEffect *crearSonido(const QString &ruta, double volumen);
    void reproducirSonido(QSoundEffect *sonido);
    static QString rutaMusica(Musica pista);
    static int prioridadVoz(Voz cual);

    static GestorAudio *unico;

    QMediaPlayer *reproductor;
    QAudioOutput *salidaMusica;
    Musica musicaActual;
    bool musicaPausada;

    std::map<Efecto, QSoundEffect *> efectos;
    std::map<Voz, std::vector<QSoundEffect *>> voces;
    std::vector<QSoundEffect *> pendientes;

    QSoundEffect *vozActual;
    int prioridadVozActual;
    double volumenEfectos;
    double volumenVoces;
};

#endif
