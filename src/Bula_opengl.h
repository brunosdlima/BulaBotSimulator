#pragma once
#include <GL/glew.h>
#include <iostream>
#include <unordered_map>
#include <vector>

#include "glm/glm.hpp"
#include "stb_image/stb_image.h"

class VertexBuffer {
private:
   unsigned int m_RendererID;
public:
   /// Creates a GPU vertex buffer and uploads the supplied vertex data.
   VertexBuffer(const void* data, unsigned int size) { 
      glGenBuffers(1, &m_RendererID);  //How many buffers, pointer to unsigned int which will be the buffer (writes in this integer memory)
      //Every time you want to update position you must bind again (recopy next two functions)
      glBindBuffer(GL_ARRAY_BUFFER, m_RendererID);//Select this as an array, Select the current buffer for usage
      glBufferData(GL_ARRAY_BUFFER, size, data, GL_DYNAMIC_DRAW); //Target as an array, size of the buffer, provided data (null for no data), usage
   };
   /// Releases the OpenGL buffer owned by this instance.
   ~VertexBuffer() {
      glDeleteBuffers(1, &m_RendererID); //How many buffers to be deleted, adress of deleted buffers
      std::cout << "Vertex was destructed" << std::endl;
   };
   /// Makes this vertex buffer the active array-buffer object.
   void Bind()const {
      glBindBuffer(GL_ARRAY_BUFFER, m_RendererID);//Select this as an array, Select the current buffer for usage
   };
   /// Unbinds the currently active array-buffer object.
   void Unbind()const {
      glBindBuffer(GL_ARRAY_BUFFER, 0);//Select this as an array, Select the current buffer for usage
   };
};

struct VertexBufferElement {
   unsigned int type;
   unsigned int count;
   unsigned char normalized;
   /// Returns the byte size of a supported OpenGL vertex attribute type.
   static unsigned int GetSizeOfType(unsigned int type) {
      switch (type) {
      case GL_FLOAT: return sizeof(GL_FLOAT);
      case GL_UNSIGNED_INT: return sizeof(GL_UNSIGNED_INT);
      case GL_UNSIGNED_BYTE: return sizeof(GL_UNSIGNED_BYTE);
      }
      return 0;
   };
};

class VertexBufferLayout {
private:
   std::vector<VertexBufferElement>m_Elements;
   unsigned int m_Stride;
public:
   /// Starts a layout with no attributes and a zero-byte stride.
   VertexBufferLayout() : m_Stride(0) {

   };
   ~VertexBufferLayout() {

   };

   template <typename T>
   /// Unsupported layout types intentionally trigger a compile-time assertion.
   void Push(unsigned int count) {
      static_assert(false);
   };
   template <>
   /// Adds a float vertex attribute and updates the vertex stride.
   void Push<float>(unsigned int count) {
      m_Elements.push_back({ GL_FLOAT,count,GL_FALSE });
      m_Stride += VertexBufferElement::GetSizeOfType(GL_FLOAT) * count;
   };
   template <>
   /// Adds an unsigned-integer vertex attribute and updates the vertex stride.
   void Push<unsigned int>(unsigned int count) {
      m_Elements.push_back({ GL_UNSIGNED_INT,count,GL_FALSE });
      m_Stride += VertexBufferElement::GetSizeOfType(GL_UNSIGNED_INT) * count;
   };
   template <>
   /// Adds a normalized unsigned-byte attribute and updates the vertex stride.
   void Push<unsigned char>(unsigned int count) {
      m_Elements.push_back({ GL_UNSIGNED_BYTE,count,GL_TRUE });
      m_Stride += VertexBufferElement::GetSizeOfType(GL_UNSIGNED_BYTE) * count;
   };


   /// Returns the ordered list of attributes in this layout.
   inline const std::vector<VertexBufferElement> GetElements() const& { return m_Elements; }
   /// Returns the byte distance between consecutive vertices.
   inline unsigned int GetStride() const { return m_Stride; }

};

class VertexArray {
private:
   unsigned int m_RendererID;
public:
   /// Creates an empty OpenGL vertex-array object.
   VertexArray() {
      glGenVertexArrays(1, &m_RendererID);
   };
   /// Releases the OpenGL vertex-array object.
   ~VertexArray() {
      glDeleteVertexArrays(1, &m_RendererID);
   };
   /// Makes this vertex array the active VAO.
   void Bind() const {
      glBindVertexArray(m_RendererID);
   };
   /// Unbinds the currently active VAO.
   void Unbind() const {
      glBindVertexArray(0);
   };
   /// Connects a vertex buffer and layout to the corresponding vertex attributes.
   void AddBuffer(const VertexBuffer& vb, const VertexBufferLayout& layout) {
      Bind();
      vb.Bind();
      unsigned int offset = 0;
      const auto& elements = layout.GetElements();
      for (unsigned int i = 0; i < elements.size(); i++) {
         const auto& element = elements[i];
         glEnableVertexAttribArray(i); //Enable vertex attribute fo usage
         //This function is called for each attribute
         glVertexAttribPointer(i, element.count, element.type, element.normalized, layout.GetStride(), (const void*)offset);//Index for the current attribute, Size of the attribute (not in bytes), type of the data, normalize?, size between two vertex (stride), pointer to the beggining of the desired attribute
         offset += element.count * VertexBufferElement::GetSizeOfType(element.type);
      }
   };
};

class IndexBuffer {
private:
   unsigned int m_RendererID;
   unsigned int m_Count;
public:
   /// Creates an element buffer and uploads triangle or line index data.
   IndexBuffer(const unsigned int* data, unsigned int count) : m_Count(count) {
      glGenBuffers(1, &m_RendererID);  //How many buffersindices, pointer to unsigned int which will be the buffer indices (writes in this integer memory)
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_RendererID);//Select this as an array, Select the current buffer for usage
      glBufferData(GL_ELEMENT_ARRAY_BUFFER, count * sizeof(unsigned int), data, GL_DYNAMIC_DRAW); //Target as an array, size of the buffer, provided data (null for no data), usage
   };
   /// Releases the OpenGL index buffer.
   ~IndexBuffer() {
      glDeleteBuffers(1, &m_RendererID); //How many buffers to be deleted, adress of deleted buffers
      std::cout << "Index was destructed" << std::endl;
   };
   /// Makes this element buffer active.
   void Bind() const {
      glBindBuffer(GL_ARRAY_BUFFER, m_RendererID);//Select this as an array, Select the current buffer for usage
   };
   /// Unbinds the currently active element buffer.
   void Unbind() const {
      glBindBuffer(GL_ARRAY_BUFFER, 0);//Select this as an array, Select the current buffer for usage
   };
   /// Returns the number of indices stored in this buffer.
   inline unsigned int GetCount() const { return m_Count; };
};

struct ShaderProgramSource {
   std::string VertexSource;
   std::string FragmentSource;
};

class Shader {
private:
   unsigned int m_RendererID;
   std::string m_filepath;

   /// Returns a cached uniform location, querying OpenGL when it is first requested.
   int GetUniformLocation(const std::string& name) {
      if (m_UniformLocationCache.find(name) != m_UniformLocationCache.end()) { return m_UniformLocationCache[name]; }

      int location = glGetUniformLocation(m_RendererID, name.c_str()); //Get the location of the variable u_color to use in the next function
      if (location == -1) std::cout << "Warning : uniform "<< name << " does not exists!!!" << std::endl;
      return m_UniformLocationCache[name] = location;
      return location;
   }
   /// Reads a shader file containing #shader vertex and #shader fragment sections.
   ShaderProgramSource ParseShader(const std::string filepath) {
      std::ifstream stream(filepath); //Used to store the path of the file
      enum class shaderType {
         NONE = -1, VERTEX = 0, FRAGMENT = 1
      };
      std::string line;               //Used to read each line of the file
      std::stringstream ss[2];         //Used to read from file and store at shader
      shaderType type = shaderType::NONE;
      while (getline(stream, line)) { //Loop until it reaches the end of the file
         if (line.find("#shader") != std::string::npos) { // Checking if the line contains #shader (std::string::npos means invalid stream position)
            if (line.find("vertex") != std::string::npos) { // Checking if the line contains #shader
               type = shaderType::VERTEX;
            }
            else if (line.find("fragment") != std::string::npos) { // Checking if the line contains #shader
               type = shaderType::FRAGMENT;
            }
         }
         else { // If the file is not setting up the type of the shader then it needs to be assigned to that shader
            ss[(int)type] << line << "\n";
         }
      }
      return { ss[0].str(), ss[1].str() };
   }
   /// Compiles one vertex or fragment shader and reports compile errors.
   unsigned int compileShader(unsigned int type, const std::string& source) {
      unsigned int id = glCreateShader(type); //Create a Shader and assign it to id
      const char* src = source.c_str(); //Go to the beggining of the source (argument of the function)
      glShaderSource(id, 1, &src, nullptr); //Shader, how many source codes, pointer to the actual pointer, length (null for the whole length of the string)
      glCompileShader(id); // Compile the current shader
      int result; //Used in order to check if compilation was succesfully in the next function
      glGetShaderiv(id, GL_COMPILE_STATUS, &result); // Check if compilation was sucessfully (iv stands fo integer and vector)
      if (result == GL_FALSE) {
         int length; //Used to get the size of the error message in next function
         glGetShaderiv(id, GL_INFO_LOG_LENGTH, &length); //Store the size of the error message
         char* message = (char*)alloca(length * sizeof(char)); // Creates a char with the size of the length in order to get the error message (stored on the stack)
         glGetShaderInfoLog(id, length, &length, message); // Store the error message at message
         //The next two functions print which shader has failed
         if (type == GL_VERTEX_SHADER) std::cout << "Failed to compile vertex shader!!!" << std::endl;;
         if (type == GL_FRAGMENT_SHADER) std::cout << "Failed to compile fragment shader!!!" << std::endl;;
         std::cout << message << std::endl;
         glDeleteShader(id);
         return -1;
      }

      return id;
   }
   /// Creates, links, and validates a program from vertex and fragment shader sources.
   unsigned int CreateShader(const std::string& vertexShader, const std::string& fragmentShader) {
      unsigned int program = glCreateProgram(); // Returns an unsigned integer
      unsigned int vs = compileShader(GL_VERTEX_SHADER, vertexShader); // Shader for the vertex
      unsigned int fs = compileShader(GL_FRAGMENT_SHADER, fragmentShader); // Shader for the fragment
      glAttachShader(program, vs); //Attach both shaders to current program in order to use it
      glAttachShader(program, fs); //Attach both shaders to current program in order to use it
      glLinkProgram(program);      //Program needs to be linked
      glValidateProgram(program);  //Program needs to be validated
      glDeleteShader(vs); //Delete intermediate shader for vertex
      glDeleteShader(fs); //Delete intermediate shader for fragment
      return program;
   }
   std::unordered_map<std::string, int> m_UniformLocationCache;
public:
   /// Loads and creates the shader program from the supplied shader file.
   Shader(const std::string& filepath) : m_filepath(filepath), m_RendererID(0) {
      ShaderProgramSource source = ParseShader(filepath); // Testing program
      m_RendererID = CreateShader(source.VertexSource, source.FragmentSource); // Assign the code to current shader
   }
   /// Releases the compiled shader program.
   ~Shader() {
      glDeleteProgram(m_RendererID);
   }

   /// Activates this shader program.
   void Bind() const {
      glUseProgram(m_RendererID);
   }
   /// Deactivates shader programs.
   void Unbind() const {
      glUseProgram(0);
   }

   /// Sets an integer uniform.
   void setUniform1i(const std::string& name, int value) {
      glUniform1i(GetUniformLocation(name), value);
   }
   /// Sets a float uniform.
   void setUniform1f(const std::string& name, float value) {
      glUniform1f(GetUniformLocation(name), value);
   }
   /// Sets a four-component float uniform, such as RGBA color.
   void setUniform4f(const std::string& name, float v0, float v1, float v2, float v3) {
      glUniform4f(GetUniformLocation(name), v0, v1, v2, v3);
   }
   /// Sets a 4x4 matrix uniform, such as the model-view-projection matrix.
   void setUniformMat4f(const std::string& name, const glm::mat4& Matrix) {
      glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, &Matrix[0][0]); //the second argument asks ow many matrix we are passing as argument, The third argument is asking if the matrix needs to be transposed
   }
};

class Renderer {
private:

public:
   /// Creates a renderer with no persistent OpenGL state of its own.
   Renderer() {

   }
   /// Clears the color buffer before the next frame is drawn.
   void Clear() const{
      glClear(GL_COLOR_BUFFER_BIT);
   }
   /// Binds all draw inputs and renders indexed triangles from the VAO.
   void Draw(const VertexArray& va, const IndexBuffer& ib, const Shader& shader) const {
      shader.Bind();
      va.Bind();
      ib.Bind();
      glDrawElements(GL_TRIANGLES, ib.GetCount(), GL_UNSIGNED_INT, nullptr); //Drawing triangles, number of indices, type of indices, pointer to the index buffer (remember to bind ibo then use nullptr)
   }

};

class Texture {
private:
   unsigned int m_RendererID;
   std::string m_filepath;
   unsigned char* m_LocalBuffer;
   int m_Width, m_Height, m_BPP; //BPP bits per pixel
   
public:
   /// Loads an image, creates a 2D texture, and configures linear filtering.
   Texture(const std::string& path) : m_RendererID(0), m_filepath(path), m_LocalBuffer(nullptr), m_Width(0), m_Height(0), m_BPP(0){
      stbi_set_flip_vertically_on_load(1); //Function to flip PNG image
      m_LocalBuffer = stbi_load(path.c_str(), &m_Width, &m_Height, &m_BPP, 4);

      glGenTextures(1, &m_RendererID);
      glBindTexture(GL_TEXTURE_2D, m_RendererID);
      
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_Width, m_Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_LocalBuffer);
      glBindTexture(GL_TEXTURE_2D, 0);
      if (m_LocalBuffer) stbi_image_free(m_LocalBuffer);
   }

   /// Releases the OpenGL texture object.
   ~Texture() {
      glDeleteTextures(1, &m_RendererID);
   }
   /// Binds this texture to the selected texture unit.
   void Bind(unsigned int slot = 0) const {
      glActiveTexture(GL_TEXTURE0 + slot);
      glBindTexture(GL_TEXTURE_2D, m_RendererID);
   }
   /// Unbinds the currently active 2D texture.
   void Unbind() const {
      glBindTexture(GL_TEXTURE_2D, 0);
   }
   /// Returns the texture width in pixels.
   inline int GetWidth() const { return m_Width; }
   /// Returns the texture height in pixels.
   inline int GetHeight() const { return m_Height; }
   /// Returns the source image bit depth per pixel.
   inline int GetBPP() const { return m_BPP; }
};

class Input {
private:
   GLFWwindow* window;
   int button;
   int keycode;
public:
   
   /// Initializes keyboard and mouse input for the supplied GLFW window.
   Input(GLFWwindow* current_window) : window(current_window),button(0), keycode(0){
   }

   /// Returns the most recently stored mouse button value.
   int GetButton() {
      return (*this).button;
   }

   /// Checks whether a keyboard key is currently pressed or repeating.
   bool IsKeyPressed(int keycode) {
      auto state = glfwGetKey(window, keycode);
      return state == GLFW_PRESS || state == GLFW_REPEAT;
   }
   /// Checks whether the requested mouse button is currently pressed.
   bool IsMouseButtonPressed(int button) {
      auto state = glfwGetMouseButton(window, button);
      return state == GLFW_PRESS;
   }
   /// Returns the cursor position in window coordinates.
   std::pair<float,float> GetMousePosition() {
      double mousex, mousey;
      glfwGetCursorPos(window, &mousex, &mousey);
      return { (float)mousex, (float)mousey };
   }
   /// Returns the cursor X coordinate in window coordinates.
   float GetMouseX() {
      double mousex, mousey;
      glfwGetCursorPos(window, &mousex, &mousey);
      return (float)mousex;
   }
   /// Returns the cursor Y coordinate in window coordinates.
   float GetMouseY() {
      double mousex, mousey;
      glfwGetCursorPos(window, &mousex, &mousey);
      return (float)mousey;
   }
};