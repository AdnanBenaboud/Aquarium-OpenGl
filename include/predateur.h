#ifndef PREDATEUR_H
#define PREDATEUR_H

#include "poisson.h"

// Un prédateur est un poisson un peu plus lent qui chasse les poissons classiques.
class Predateur : public Poisson
{
public:
    Predateur(glm::vec3 position, glm::vec3 vitesse);

    // Avance moins vite qu'un poisson classique.
    void bouger() override;

    // Distance parcourue en un tour.
    float get_pas();

    // Si une proie est à moins de chase_range, oriente le prédateur vers la plus proche.
    // Renvoie true si une proie est poursuivie.
    bool chasser(std::vector<Poisson>& proies);

    // Priorités : éviter les murs, sinon chasser, sinon se comporter comme un poisson
    // classique vis-à-vis des autres prédateurs.
    void deplacement_predateur(std::vector<Poisson>& proies,
                               std::vector<Poisson> predateurs,
                               glm::vec3 dimensions_aquarium);

    // Mange (retire de la liste) les proies plus proches que la distance parcourue en un tour.
    // Renvoie le nombre de proies mangées.
    int manger(std::vector<Poisson>& proies);

protected:
    static inline float vitesse_relative = 0.8f; // fraction de la vitesse d'un poisson classique
    static inline float chase_range = 15.f;      // rayon dans lequel une proie est repérée
};

#endif // PREDATEUR_H
