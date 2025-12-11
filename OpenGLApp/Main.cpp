#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>


#include "stb_image.h"

#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>

// --- IMPOSTAZIONI ---
const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

// Variabili globali per la logica di gioco
glm::vec3 cubePos(0.0f, 0.0f, 0.0f); // Posizione del cubo
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Camera settings (Visuale dall'alto - Top Down)
// Mettiamo la camera in alto sull'asse Y, che guarda verso il basso
glm::vec3 cameraPos(0.0f, 15.0f, 10.0f); // Alta e leggermente indietro
glm::vec3 cameraTarget(0.0f, 0.0f, 0.0f);
glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);

// --- CLASSE SHADER (Basata su PDF Part II - Slide 33) ---
class Shader {
public:
    unsigned int ID;
    // Constructor reads and builds the shader
    Shader(const char* vertexSource, const char* fragmentSource, bool isSourceCode = true) {
        // 1. Compile shaders
        unsigned int vertex, fragment;
        int success;
        char infoLog[512];

        // Vertex Shader
        vertex = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertex, 1, &vertexSource, NULL);
        glCompileShader(vertex);
        checkCompileErrors(vertex, "VERTEX");

        // Fragment Shader
        fragment = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragment, 1, &fragmentSource, NULL);
        glCompileShader(fragment);
        checkCompileErrors(fragment, "FRAGMENT");

        // Shader Program
        ID = glCreateProgram();
        glAttachShader(ID, vertex);
        glAttachShader(ID, fragment);
        glLinkProgram(ID);
        checkCompileErrors(ID, "PROGRAM");

        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }
    // Use the program
    void use() {
        glUseProgram(ID);
    }
    // Utility functions
    void setMat4(const std::string& name, const glm::mat4& mat) const {
        glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
    }
    void setInt(const std::string& name, int value) const {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), value);
    }

private:
    void checkCompileErrors(unsigned int shader, std::string type) {
        int success;
        char infoLog[1024];
        if (type != "PROGRAM") {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success) {
                glGetShaderInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "ERROR::SHADER_COMPILATION_ERROR of type: " << type << "\n" << infoLog << "\n" << std::endl;
            }
        }
        else {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success) {
                glGetProgramInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "ERROR::PROGRAM_LINKING_ERROR of type: " << type << "\n" << infoLog << "\n" << std::endl;
            }
        }
    }
};

// --- SORGENTI SHADER (Hardcoded per semplicità, come da PDF Part I slide 53) ---
const char* vertexShaderSource = "#version 330 core\n"
"layout (location = 0) in vec3 aPos;\n"
"layout (location = 1) in vec2 aTexCoord;\n"
"out vec2 TexCoord;\n"
"uniform mat4 model;\n"
"uniform mat4 view;\n"
"uniform mat4 projection;\n"
"void main()\n"
"{\n"
"   gl_Position = projection * view * model * vec4(aPos, 1.0);\n"
"   TexCoord = aTexCoord;\n"
"}\0";

const char* fragmentShaderSource = "#version 330 core\n"
"out vec4 FragColor;\n"
"in vec2 TexCoord;\n"
"uniform sampler2D texture1;\n"
"void main()\n"
"{\n"
"   FragColor = texture(texture1, TexCoord);\n"
"}\n\0";


// --- GESTIONE INPUT (WASD) - Basato su PDF Part I slide 25 ---
void processInput(GLFWwindow* window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    float velocity = 5.0f * deltaTime; // Velocità costante indipendente dal framerate

    // Movimento sul piano X/Z
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        cubePos.z -= velocity;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        cubePos.z += velocity;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        cubePos.x -= velocity;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        cubePos.x += velocity;
}

// --- GESTIONE MOUSE (CLICK TO MOVE) ---
// Utilizza glm::unProject (inversa della pipeline descritta nel PDF III slide 18)
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
    {
        double xpos, ypos;
        glfwGetCursorPos(window, &xpos, &ypos);

        // 1. Otteniamo le matrici correnti
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + glm::vec3(0.0f, -1.0f, -0.5f), cameraUp);

        // 2. Definiamo la viewport
        glm::vec4 viewport(0.0f, 0.0f, (float)SCR_WIDTH, (float)SCR_HEIGHT);

        // 3. Calcoliamo il raggio dal mouse nel mondo 3D (Near plane e Far plane)
        // Y del mouse va invertita perché le coordinate schermo hanno l'origine in alto a sx
        glm::vec3 winPosNear(xpos, SCR_HEIGHT - ypos, 0.0f);
        glm::vec3 winPosFar(xpos, SCR_HEIGHT - ypos, 1.0f);

        glm::vec3 rayStart = glm::unProject(winPosNear, view, projection, viewport);
        glm::vec3 rayEnd = glm::unProject(winPosFar, view, projection, viewport);

        // 4. Raycasting: Intersezione raggio con il piano orizzontale (Y = 0)
        // Equazione retta: P = Start + t * Dir
        // Vogliamo trovare t quando P.y = 0
        glm::vec3 rayDir = glm::normalize(rayEnd - rayStart);

        if (rayDir.y != 0.0f) // Evitiamo divisione per zero
        {
            float t = (0.0f - rayStart.y) / rayDir.y;
            glm::vec3 intersectPos = rayStart + rayDir * t;

            // Aggiorniamo la posizione del cubo
            cubePos.x = intersectPos.x;
            cubePos.z = intersectPos.z;
            std::cout << "Click mouse! Cubo spostato a X: " << cubePos.x << " Z: " << cubePos.z << std::endl;
        }
    }
}

// --- CALLBACK RIDIMENSIONAMENTO (Part I slide 18) ---
void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main()
{
    // 1. Inizializzazione GLFW (Part I slide 6)
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // 2. Creazione Finestra (Part I slide 10)
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Progetto OpenGL - Cubo Interattivo", NULL, NULL);
    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback); // Registro callback mouse

    // 3. Inizializzazione GLAD (Part I slide 14)
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glEnable(GL_DEPTH_TEST); // Abilita Z-Buffer (Part III slide 41)

    // 4. Compilazione Shader usando la classe (Part II)
    Shader ourShader(vertexShaderSource, fragmentShaderSource);

    // 5. Definizione Vertici Cubo con coordinate Texture (Part III slide 38)
    float vertices[] = {
        -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,

        -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,

        -0.5f,  0.5f,  0.5f,  1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  1.0f, 0.0f,

         0.5f,  0.5f,  0.5f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  0.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 0.0f,

        -0.5f, -0.5f, -0.5f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  1.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  1.0f, 0.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, 1.0f,

        -0.5f,  0.5f, -0.5f,  0.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  0.0f, 1.0f
    };

    // Configurazione VAO e VBO (Part I slide 72)
    unsigned int VBO, VAO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // Attributo Posizione (location = 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // Attributo Texture (location = 1)
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // 6. Caricamento Texture (Part II slide 64)
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    // Wrapping parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    // Filtering parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int width, height, nrChannels;
    // Carica immagine (assicurati che container.jpg sia nella cartella)
    unsigned char* data = stbi_load("container.jpg", &width, &height, &nrChannels, 0);
    if (data) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    else {
        std::cout << "Failed to load texture" << std::endl;
    }
    stbi_image_free(data);

    ourShader.use();
    ourShader.setInt("texture1", 0);

    // --- RENDER LOOP (Part I slide 19) ---
    while (!glfwWindowShouldClose(window))
    {
        // Calcolo DeltaTime (Part III slide 56)
        float currentFrame = glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // Input
        processInput(window);

        // Render
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); // Pulisci anche Depth buffer

        // Attiva texture
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);

        ourShader.use();

        // --- TRASFORMAZIONI (Part III) ---

        // 1. Projection Matrix (Perspective)
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        ourShader.setMat4("projection", projection);

        // 2. View Matrix (Camera LookAt - Part III slide 51)
        // La camera è fissa in alto, ma guarda il centro della scena, inclinata per vedere il 3D
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + glm::vec3(0.0f, -1.0f, -0.5f), cameraUp);
        ourShader.setMat4("view", view);

        // 3. Model Matrix (Posizione Cubo)
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, cubePos);
        // Aggiungiamo una rotazione continua per soddisfare il requisito "animate contents"
        model = glm::rotate(model, (float)glfwGetTime(), glm::vec3(0.0f, 1.0f, 0.0f));
        ourShader.setMat4("model", model);

        // Disegna il cubo
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);

        // Swap buffers e Poll IO events
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // De-allocazione risorse
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);

    glfwTerminate();
    return 0;
}