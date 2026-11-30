#include "rig_document.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        return 1;
    }
    try
    {
        const auto path = std::filesystem::u8path(argv[1]);
        const auto document = importGlb(path);
        const auto& skeleton = document.skeleton;
        if (document.meshes.size() != 1 || document.skins.size() != 1 ||
            skeleton.nodes().size() != 4 || skeleton.nodes().back().parent != SkeletonNodeId{2})
        {
            throw std::runtime_error("Unexpected default scene structure");
        }
        const auto& mesh = document.meshes[0];
        const auto& joints = document.skins[0];
        if (mesh.skin != 0 || mesh.vertices.size() != 2450 || mesh.indices.size() != 14112 ||
            joints.size() != 2 || joints[0].node != 3 || joints[1].node != 1 ||
            mesh.influences.front().joints[1] != 1 || mesh.influences.front().weights[1] != 1.0f)
        {
            throw std::runtime_error("Incorrect mesh or skin ordering");
        }
        if (std::abs(skeleton.restGlobal(3)[3].x - 1.5f) > 0.0001f ||
            std::abs((skeleton.restGlobal(3) * joints[0].inverseBind)[3].x) > 0.0001f)
        {
            throw std::runtime_error("Incorrect rest pose or inverse bind");
        }
        try
        {
            importGlb(path.parent_path() / "missing.glb");
        }
        catch (const std::runtime_error&)
        {
            return 0;
        }
        throw std::runtime_error("Accepted a missing GLB");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
