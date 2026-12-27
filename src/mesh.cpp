#include "mesh.hpp"
#include <assimp/Importer.hpp>
#include <assimp/mesh.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

Mesh read_scene(const aiScene* scene) {
    std::vector<f32> data;
    std::vector<u32> indices;
    ObjBounds bounds = {
        glm::vec3(-0.5),
        glm::vec3(+0.5),
    };

    for (int i = 0; i < scene->mNumMeshes; i++) {
        const aiMesh* mesh = scene->mMeshes[i];
        const uint32_t baseVertex = static_cast<uint32_t>(data.size() / 11);

        auto vec = mesh->mAABB.mMin;
        bounds.min = { vec.x, vec.y, vec.z };

        vec = mesh->mAABB.mMax;
        bounds.max = { vec.x, vec.y, vec.z };

        for (unsigned int j = 0; j < mesh->mNumVertices; j++) {
            const aiVector3D position = mesh->mVertices[j];
            const aiVector3D normal = mesh->HasNormals()
                                          ? mesh->mNormals[j]
                                          : aiVector3D(0.0f, 1.0f, 0.0f);
            const aiVector3D texture = mesh->HasTextureCoords(0)
                                           ? mesh->mTextureCoords[0][j]
                                           : aiVector3D(0.0f, 0.0f, 0.0f);

            data.push_back(position.x);
            data.push_back(position.y);
            data.push_back(position.z);
            data.push_back(1.0f);
            data.push_back(1.0f);
            data.push_back(1.0f);
            data.push_back(texture.x);
            data.push_back(texture.y);
            data.push_back(normal.x);
            data.push_back(normal.y);
            data.push_back(normal.z);
        }

        for (unsigned int j = 0; j < mesh->mNumFaces; j++) {
            const aiFace face = mesh->mFaces[j];
            if (face.mNumIndices < 3) {
                continue;
            }
            indices.push_back(baseVertex + face.mIndices[0]);
            indices.push_back(baseVertex + face.mIndices[1]);
            indices.push_back(baseVertex + face.mIndices[2]);
        }
    }

    return Mesh{
        std::move(data),
        std::move(indices),
        bounds,
    };
}

Mesh Mesh::read(std::string path) {
    Assimp::Importer importer;
    auto scene = importer.ReadFile(
        path,
        aiProcess_Triangulate | aiProcess_FlipUVs |
            aiProcess_JoinIdenticalVertices | aiProcess_GenBoundingBoxes
    );

    return read_scene(scene);
}

Mesh Mesh::read(std::span<const u8> data) {
    Assimp::Importer importer;
    auto scene = importer.ReadFileFromMemory(
        data.data(),
        data.size(),
        aiProcess_Triangulate | aiProcess_FlipUVs |
            aiProcess_JoinIdenticalVertices | aiProcess_GenBoundingBoxes
    );

    return read_scene(scene);
}

void Mesh::draw(VBO& vbo) const {
    vbo.data(data, GL_STATIC_DRAW);
    glDrawElements(
        GL_TRIANGLES,
        static_cast<GLsizei>(indices.size()),
        GL_UNSIGNED_INT,
        indices.data()
    );
}
