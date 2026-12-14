#include <vector>
#include <string>
#include <sstream>
#include <iostream>
#include <fstream>
#include <SDL2/SDL.h>

struct float3 {
    float x, y, z;
};

// Highly inefficient and incomplete obj parser
std::vector<float3> LoadObjFile(const std::string& objString) {
    std::vector<float3> allPoints;
    std::vector<float3> trianglePoints; // each set of 3 points is a triangle

    std::istringstream stream(objString);
    std::string line;

    while (std::getline(stream, line)) {
        if (line.rfind("v ", 0) == 0) { // vertex positions
            std::istringstream lineStream(line.substr(2));
            float x, y, z;
            if (lineStream >> x >> y >> z) {
                allPoints.push_back({x, y, z});
            }
        } 
        else if (line.rfind("f ", 0) == 0) { // face indices
            std::istringstream lineStream(line.substr(2));
            std::string group;
            int i = 0;

            while (lineStream >> group) {
                // Parse the first integer before any '/'
                int pointIndex = std::stoi(group) - 1; // subtract one since indices start at 1 in obj

                if (i >= 3) {
                    size_t n = trianglePoints.size();
                    trianglePoints.push_back(trianglePoints[n - (3 * i - 6)]); // n-gon triangle fan
                    trianglePoints.push_back(trianglePoints[trianglePoints.size() - 2]); // n-gon triangle fan
                }
                trianglePoints.push_back(allPoints[pointIndex]);
                i++;
            }
        }
    }

    return trianglePoints;
}

int main() {
    std::ifstream file("cube.obj");
    if (!file) {
        std::cerr << "could not open cube.obj\n";
        return 1;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();   // read the whole file

    std::vector<float3> points = LoadObjFile(buffer.str());
    std::cout << points.size() << " points\n";
    for (const float3& p : points) {
        std::cout << p.x << " " << p.y << " " << p.z << "\n";
    }
    return 0;
}