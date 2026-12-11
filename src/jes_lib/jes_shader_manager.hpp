#pragma once
#include "jes_shader_vars.hpp"
#include <memory>
#include <string>
namespace JES::spectralium {
struct ShaderArtifact { ShaderSchema schema; std::string binary; };
class ShaderManager {
public:
 static ShaderManager& instance();
 void set_builtin(std::string source);
 std::shared_ptr<const ShaderArtifact> get(const std::string& source, bool fallback = true);
 ~ShaderManager();
private:
 ShaderManager();
 struct Impl;
 std::unique_ptr<Impl> impl;
};
}
