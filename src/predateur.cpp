#include "predateur.h"

Predateur::Predateur(glm::vec3 position, glm::vec3 vitesse) : Poisson(position, vitesse) {
}

void Predateur::bouger(){
    this->position += this->vitesse * vitesse_relative;
}

float Predateur::get_pas(){
    return glm::length(this->vitesse) * vitesse_relative;
}

bool Predateur::chasser(std::vector<Poisson>& proies){
    float dist_min = chase_range;
    Poisson* cible = nullptr;
    for (Poisson& proie : proies){
        float d = this->distance(proie);
        if (d < dist_min){
            dist_min = d;
            cible = &proie;
        }
    }
    if (cible == nullptr) return false;

    glm::vec3 direction = cible->get_position() - this->position;
    if (glm::length(direction) > 0.f){
        this->vitesse += glm::normalize(direction) / 2.f;   // virage vers la proie
        this->vitesse = glm::normalize(this->vitesse);
    }
    return true;
}

void Predateur::deplacement_predateur(std::vector<Poisson>& proies,
                                      std::vector<Poisson> predateurs,
                                      glm::vec3 dimensions_aquarium){
    if (!this->eviter_mur(dimensions_aquarium)){
        if (!this->chasser(proies)){
            if (!this->eviter_poisson(predateurs, dimensions_aquarium)){
                this->aligner(predateurs);
            }
        }
    }
    this->bouger();
}

int Predateur::manger(std::vector<Poisson>& proies){
    float pas = this->get_pas();
    int n = 0;
    for (auto it = proies.begin(); it != proies.end();){
        if (this->distance(*it) < pas){
            it = proies.erase(it);
            n++;
        } else {
            ++it;
        }
    }
    return n;
}
