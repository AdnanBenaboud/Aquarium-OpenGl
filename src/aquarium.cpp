#include "aquarium.h"
#include <random>
#include <glm/glm.hpp>
#include "iostream"

Aquarium::Aquarium(int n, glm::vec3 dimensions_aquarium, int nb_predateurs):dimensions_aquarium(dimensions_aquarium){
    this->liste_poissons = std::vector<Poisson>();
    std::random_device rd;  // Will be used to obtain a seed for the random number engine
    std::mt19937 gen(rd()); // Standard mersenne_twister_engine seeded with rd()
    std::uniform_real_distribution<> disx(0.0, dimensions_aquarium.x);
    std::uniform_real_distribution<> disy(0.0, dimensions_aquarium.y);
    std::uniform_real_distribution<> disz(0.0, dimensions_aquarium.z);
    std::uniform_real_distribution<> disv(0.0, 1.0);

    auto position_aleatoire = [&]() { return glm::vec3(disx(gen), disy(gen), disz(gen)); };
    auto vitesse_aleatoire  = [&]() { return glm::normalize(glm::vec3(disv(gen), disv(gen), disv(gen))); };

    for (int i=0; i<n; i++){
        liste_poissons.push_back(Poisson(position_aleatoire(), vitesse_aleatoire()));
    }
    for (int i=0; i<nb_predateurs; i++){
        liste_predateurs.push_back(Predateur(position_aleatoire(), vitesse_aleatoire()));
    }
}
glm::vec3 Aquarium::get_dimensions(){
    return this->dimensions_aquarium;
}
std::vector<Poisson> Aquarium::get_poissons(){
    return this->liste_poissons;
}
std::vector<Predateur> Aquarium::get_predateurs(){
    return this->liste_predateurs;
}
void Aquarium::update(){
    for (Poisson &poisson : liste_poissons){
        poisson.deplacement(liste_poissons, dimensions_aquarium);
    }

    // Les prédateurs se comportent comme des poissons classiques entre eux
    std::vector<Poisson> predateurs(liste_predateurs.begin(), liste_predateurs.end());
    for (Predateur &predateur : liste_predateurs){
        predateur.deplacement_predateur(liste_poissons, predateurs, dimensions_aquarium);
        int manges = predateur.manger(liste_poissons);
        if (manges > 0){
            std::cout << "Un poisson a été mangé ! Il reste "
                      << liste_poissons.size() << " poissons." << std::endl;
        }
    }
}
