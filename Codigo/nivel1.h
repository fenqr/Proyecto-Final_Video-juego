#ifndef NIVEL1_H
#define NIVEL1_H

#include "nivel.h"

class Robin;

// Nivel 1: terrazas sagradas en vista cenital con cámara fija.
class Nivel1 : public Nivel
{
public:
    explicit Nivel1(QGraphicsScene *escena);
    ~Nivel1() override;

    void inicializar() override;
    void actualizar(double dt, const EstadoTeclado &teclas) override;

    Robin *obtenerRobin() const;

private:
    Robin *robin;   // propiedad de Nivel1
};

#endif // NIVEL1_H
