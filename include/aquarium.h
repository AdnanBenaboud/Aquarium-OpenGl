#ifndef AQUARIUM_H
#define AQUARIUM_H

#include <vector>
#include "poisson.h"
#include "predateur.h"

class Aquarium
{
public:
    Aquarium(int n, glm::vec3 dimensions_aquarium, int nb_predateurs = 0);
    glm::vec3 get_dimensions();
    std::vector<Poisson> get_poissons();
    std::vector<Predateur> get_predateurs();
    void update();
private:
    glm::vec3 dimensions_aquarium;
    std::vector<Poisson> liste_poissons;
    std::vector<Predateur> liste_predateurs;

};

#endif // AQUARIUM_H
