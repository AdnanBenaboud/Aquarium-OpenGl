#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "aquarium.h"
#include <cmath>
#include <algorithm>
#include "modele_poisson.h"
#include <cstdlib>
#include <ctime>

// ---------- Shaders ----------
static std::string lireFichier(const std::string& chemin) {
    std::ifstream f(chemin);
    if (!f) { std::cerr << "Impossible d'ouvrir " << chemin << std::endl; return ""; }
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static GLuint compiler(GLenum type, const std::string& src) {
    GLuint s = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(s, 1, &c, nullptr);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, 1024, nullptr, log);
        std::cerr << "Erreur de compilation shader :\n" << log << std::endl;
    }
    return s;
}

GLuint chargerShaders(const std::string& vert, const std::string& frag) {
    GLuint vs = compiler(GL_VERTEX_SHADER, lireFichier(vert));
    GLuint fs = compiler(GL_FRAGMENT_SHADER, lireFichier(frag));
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    GLint ok;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(prog, 1024, nullptr, log);
        std::cerr << "Erreur d'édition de liens :\n" << log << std::endl;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

// ---------- Caméra libre ----------
struct Camera {
    glm::vec3 position = glm::vec3(50.f, 30.f, 130.f);
    float yaw = -90.f;   // regarde vers -Z
    float pitch = -10.f;
    glm::vec3 avant() const {
        glm::vec3 d;
        d.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        d.y = sin(glm::radians(pitch));
        d.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
        return glm::normalize(d);
    }
    glm::mat4 vue() const {
        return glm::lookAt(position, position + avant(), glm::vec3(0, 1, 0));
    }
} camera;

float dernierX = 400, dernierY = 300;
bool premiereSouris = true;
bool bouton_enfonce = false;
bool modeSuivi = false;
int idSuivi = -1;   // identifiant du poisson suivi (stable même si des poissons sont mangés)

void mouse_button_callback(GLFWwindow*, int bouton, int action, int) {
    if (bouton == GLFW_MOUSE_BUTTON_LEFT) {
        bouton_enfonce = (action == GLFW_PRESS);
        premiereSouris = true;   // évite un saut de caméra au début du glissement
    }
}

void mouse_callback(GLFWwindow*, double x, double y) {
    if (!bouton_enfonce || modeSuivi) return;
    if (premiereSouris) { dernierX = x; dernierY = y; premiereSouris = false; }
    float dx = (x - dernierX) * 0.15f;
    float dy = (dernierY - y) * 0.15f;
    dernierX = x; dernierY = y;
    camera.yaw += dx;
    camera.pitch += dy;
    if (camera.pitch > 89.f) camera.pitch = 89.f;
    if (camera.pitch < -89.f) camera.pitch = -89.f;
}

void framebuffer_size_callback(GLFWwindow*, int w, int h) {
    glViewport(0, 0, w, h);
}

void processInput(GLFWwindow* window, float dt) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
    if (modeSuivi) return; 

    float v = 40.f * dt;
    glm::vec3 avant = camera.avant();
    glm::vec3 droite = glm::normalize(glm::cross(avant, glm::vec3(0, 1, 0)));
    // ZQSD (clavier AZERTY) et WASD
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camera.position += avant * v;  // Z
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camera.position -= avant * v;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camera.position -= droite * v; // Q
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camera.position += droite * v;
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) camera.position.y += v;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) camera.position.y -= v;
    float vr = 60.f * dt;
    if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) camera.yaw   -= vr;
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) camera.yaw   += vr;
    if (glfwGetKey(window, GLFW_KEY_UP)    == GLFW_PRESS) camera.pitch += vr;
    if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS) camera.pitch -= vr;
    if (camera.pitch > 89.f)  camera.pitch = 89.f;
    if (camera.pitch < -89.f) camera.pitch = -89.f;
}

// ---------- Murs ----------
// 4 faces : fond (z=0), gauche (x=0), droite (x=L), bas (y=0). Absents : le haut et le mur avant (z=P).
// Absents : le haut (y=H) et le mur avant (z=P), pour voir dans l'aquarium.
// Ici on retire le mur avant (mur latéral), il reste donc 4 faces.
GLuint creerMurs(glm::vec3 d, int& nbSommets) {
    float L = d.x, H = d.y, P = d.z;
    float s[] = {
        // fond (z = 0)
        0,0,0,  L,0,0,  L,H,0,   0,0,0,  L,H,0,  0,H,0,
        // gauche (x = 0)
        0,0,P,  0,0,0,  0,H,0,   0,0,P,  0,H,0,  0,H,P,
        // droite (x = L)
        L,0,0,  L,0,P,  L,H,P,   L,0,0,  L,H,P,  L,H,0,
        // bas (y = 0)
        0,0,P,  L,0,P,  L,0,0,   0,0,P,  L,0,0,  0,0,0,
    };
    nbSommets = sizeof(s) / sizeof(float) / 3;

    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(s), s, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    return vao;
}

GLuint chargerTexture(const std::string& chemin, bool retourner) {
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_set_flip_vertically_on_load(retourner);
    int w, h, n;
    unsigned char* data = stbi_load(chemin.c_str(), &w, &h, &n, 4);  // force RGBA
    if (data) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(data);
    } else {
        std::cerr << "Texture introuvable : " << chemin << " (texture bleue de secours)" << std::endl;
        unsigned char bleu[4] = {40, 110, 200, 255};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, bleu);
    }
    return tex;
}

// Plan horizontal à la hauteur y = H, de (0,0) à (L,P), avec UV répétées.
GLuint creerPlanEau(glm::vec3 d) {
    float L = d.x, H = d.y, P = d.z;
    float rx = 4.f, rz = 2.f;   // nombre de répétitions de la texture
    float s[] = {
        // x, y, z,   u, v
        0, H, 0,   0,  0,
        L, H, 0,   rx, 0,
        L, H, P,   rx, rz,

        0, H, 0,   0,  0,
        L, H, P,   rx, rz,
        0, H, P,   0,  rz,
    };
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(s), s, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    return vao;
}

GLuint creerPoisson(int& nbSommets) {
    nbSommets = poisson_vertex_buffer.size();
    std::vector<float> data;
    data.reserve(nbSommets * 5);
    for (int i = 0; i < nbSommets; i++) {
        data.push_back(poisson_vertex_buffer[i].x);
        data.push_back(poisson_vertex_buffer[i].y);
        data.push_back(poisson_vertex_buffer[i].z);
        data.push_back(poisson_uv_buffer[i].x);
        data.push_back(poisson_uv_buffer[i].y);
    }
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    return vao;
}

// Matrice de rotation qui envoie l'axe +X du modèle sur la direction "avant".
glm::mat4 matriceOrientation(glm::vec3 avant) {
    glm::vec3 haut(0, 1, 0);
    if (std::fabs(glm::dot(avant, haut)) > 0.999f) haut = glm::vec3(1, 0, 0);
    glm::vec3 z = glm::normalize(glm::cross(avant, haut));
    glm::vec3 y = glm::cross(z, avant);
    return glm::mat4(glm::mat3(avant, y, z));   // colonnes : X, Y, Z du modèle
}

int main() {
    std::srand(std::time(nullptr));
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1024, 768, "Aquarium", NULL, NULL);
    if (!window) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    std::cout << glGetString(GL_RENDERER) << std::endl;

    GLuint shader = chargerShaders("shaders/mur.vert", "shaders/mur.frag");
    GLint locMVP = glGetUniformLocation(shader, "MVP");
    GLint locCouleur = glGetUniformLocation(shader, "couleur");

    Aquarium aquarium(20, glm::vec3(100, 60, 50), 3);   // 20 poissons, 3 prédateurs
    int nbSommetsMurs = 0;
    GLuint vaoMurs = creerMurs(aquarium.get_dimensions(), nbSommetsMurs);

    GLuint shaderTex = chargerShaders("shaders/tex.vert", "shaders/tex.frag");
    GLint locMVPTex = glGetUniformLocation(shaderTex, "MVP");
    GLint locAlpha  = glGetUniformLocation(shaderTex, "alpha");
    GLint locTex    = glGetUniformLocation(shaderTex, "tex");

    GLuint texEau = chargerTexture("textures/eau.jpg", true);
    GLuint vaoEau = creerPlanEau(aquarium.get_dimensions());

    GLuint texPoisson = chargerTexture("textures/texture_poisson.png", true);
    GLuint texPredateur = chargerTexture("textures/texture_predateur.png", true);
    int nbSommetsPoisson = 0;
    GLuint vaoPoisson = creerPoisson(nbSommetsPoisson);

    const float PAS = 1.0f / 30.0f;   // 30 mises à jour de simulation par seconde
    float accumulateur = 0.f;

    float dernierTemps = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        float t = glfwGetTime();
        float dt = std::min((float)(t - dernierTemps), 0.1f);
        dernierTemps = t;
        processInput(window, dt);

                // Simulation à pas fixe
        accumulateur += dt;
        while (accumulateur >= PAS) {
            aquarium.update();
            accumulateur -= PAS;
        }

        // Touches : une seule action par appui
        static bool ctrlAvant = false, mAvant = false;

        bool ctrl = glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS
                 || glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
        if (ctrl && !ctrlAvant) {
            std::vector<Poisson> liste = aquarium.get_poissons();
            if (!liste.empty()) {
                modeSuivi = !modeSuivi;
                if (modeSuivi) idSuivi = liste[std::rand() % liste.size()].get_id();   // poisson au hasard
            } else {
                modeSuivi = false;
            }
        }
        ctrlAvant = ctrl;

        // GLFW_KEY_M correspond à la touche "," d'un clavier AZERTY, d'où le test des deux
        bool m = glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS
              || glfwGetKey(window, GLFW_KEY_SEMICOLON) == GLFW_PRESS;
        if (m && !mAvant)
            std::cout << "bloub bloub les poissons" << std::endl;
        mAvant = m;

        glClearColor(0.02f, 0.05f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glm::mat4 proj = glm::perspective(glm::radians(60.f), (float)w / (float)h, 0.1f, 500.f);

        std::vector<Poisson> poissons = aquarium.get_poissons();
        std::vector<Predateur> predateurs = aquarium.get_predateurs();

        // Recherche du poisson suivi : s'il a été mangé, on revient en caméra libre
        Poisson* suivi = nullptr;
        if (modeSuivi) {
            for (Poisson& p : poissons)
                if (p.get_id() == idSuivi) { suivi = &p; break; }
            if (!suivi) {
                std::cout << "Le poisson suivi a été mangé ! Retour en caméra libre." << std::endl;
                modeSuivi = false;
            }
        }

        // Vue : caméra libre, ou caméra attachée au poisson suivi
        glm::mat4 vue = camera.vue();
        if (suivi) {
            Poisson& cible = *suivi;
            glm::vec3 pos = cible.get_position();
            glm::vec3 dir = cible.get_vitesse();
            glm::vec3 haut(0, 1, 0);
            if (std::fabs(glm::dot(dir, haut)) > 0.999f) haut = glm::vec3(0, 0, 1);
            vue = glm::lookAt(pos, pos + dir, haut);   // orientée comme le poisson
        }
        glm::mat4 PV = proj * vue;

        // 1) Poissons (opaques)
        glUseProgram(shaderTex);
        glUniform1f(locAlpha, 1.0f);
        glUniform1i(locTex, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texPoisson);
        glBindVertexArray(vaoPoisson);
        for (Poisson& p : poissons) {
            if (suivi && p.get_id() == idSuivi) continue;   // on ne dessine pas son propre poisson
            glm::mat4 modele = glm::translate(glm::mat4(1.f), p.get_position())
                             * matriceOrientation(p.get_vitesse());
            glUniformMatrix4fv(locMVPTex, 1, GL_FALSE, glm::value_ptr(PV * modele));
            glDrawArrays(GL_TRIANGLES, 0, nbSommetsPoisson);
        }

        // Prédateurs : même modèle, autre texture, un peu plus gros
        glBindTexture(GL_TEXTURE_2D, texPredateur);
        for (Predateur& p : predateurs) {
            glm::mat4 modele = glm::translate(glm::mat4(1.f), p.get_position())
                             * matriceOrientation(p.get_vitesse())
                             * glm::scale(glm::mat4(1.f), glm::vec3(1.6f));
            glUniformMatrix4fv(locMVPTex, 1, GL_FALSE, glm::value_ptr(PV * modele));
            glDrawArrays(GL_TRIANGLES, 0, nbSommetsPoisson);
        }

        // 2) Éléments translucides : pas d'écriture dans le depth buffer
        glDepthMask(GL_FALSE);

        // Surface de l'eau
        glUniformMatrix4fv(locMVPTex, 1, GL_FALSE, glm::value_ptr(PV));
        glUniform1f(locAlpha, 0.6f);
        glBindTexture(GL_TEXTURE_2D, texEau);
        glBindVertexArray(vaoEau);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Murs
        glUseProgram(shader);
        glUniformMatrix4fv(locMVP, 1, GL_FALSE, glm::value_ptr(PV));
        glUniform4f(locCouleur, 0.3f, 0.7f, 0.9f, 0.25f);        
        glBindVertexArray(vaoMurs);
        glDrawArrays(GL_TRIANGLES, 0, nbSommetsMurs);

        glDepthMask(GL_TRUE);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
