#include "DualJ/Source/QuantitySymbol.h"

#include <array>
#include <functional>
#include <utility>

namespace dualj::source {
namespace {

constexpr std::array catalog{
    QuantitySymbolCatalogEntry{QuantitySymbolId::Alpha, "alpha", "\\alpha"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Beta, "beta", "\\beta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::GammaLower, "gamma",
                               "\\gamma"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::DeltaLower, "delta",
                               "\\delta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Epsilon, "epsilon",
                               "\\epsilon"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::VarEpsilon, "varepsilon",
                               "\\varepsilon"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Zeta, "zeta", "\\zeta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Eta, "eta", "\\eta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::ThetaLower, "theta",
                               "\\theta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::VarTheta, "vartheta",
                               "\\vartheta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Iota, "iota", "\\iota"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Kappa, "kappa", "\\kappa"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::VarKappa, "varkappa",
                               "\\varkappa"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::LambdaLower, "lambda",
                               "\\lambda"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Mu, "mu", "\\mu"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Nu, "nu", "\\nu"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::XiLower, "xi", "\\xi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::PiLower, "pi", "\\pi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Rho, "rho", "\\rho"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::VarRho, "varrho", "\\varrho"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::SigmaLower, "sigma",
                               "\\sigma"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::VarSigma, "varsigma",
                               "\\varsigma"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Tau, "tau", "\\tau"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::UpsilonLower, "upsilon",
                               "\\upsilon"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::PhiLower, "phi", "\\phi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::VarPhi, "varphi", "\\varphi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Chi, "chi", "\\chi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::PsiLower, "psi", "\\psi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::OmegaLower, "omega",
                               "\\omega"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Gamma, "Gamma", "\\Gamma"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Delta, "Delta", "\\Delta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Theta, "Theta", "\\Theta"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Lambda, "Lambda", "\\Lambda"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Xi, "Xi", "\\Xi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Pi, "Pi", "\\Pi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Sigma, "Sigma", "\\Sigma"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Upsilon, "Upsilon",
                               "\\Upsilon"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Phi, "Phi", "\\Phi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Psi, "Psi", "\\Psi"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Omega, "Omega", "\\Omega"},
    QuantitySymbolCatalogEntry{QuantitySymbolId::Hbar, "hbar", "\\hbar"},
};

consteval bool catalogIsWellFormed() {
  for (std::size_t i = 0; i < catalog.size(); ++i) {
    if (catalog[i].sourceCommand.empty() ||
        catalog[i].presentationCommand.empty())
      return false;
    for (const char c : catalog[i].sourceCommand)
      if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')))
        return false;
    for (std::size_t j = i + 1; j < catalog.size(); ++j)
      if (catalog[i].id == catalog[j].id ||
          catalog[i].sourceCommand == catalog[j].sourceCommand)
        return false;
  }
  return true;
}

static_assert(catalogIsWellFormed());
static_assert(catalog.size() == 41);

[[nodiscard]] std::size_t combine(std::size_t seed, std::size_t value) {
  return seed ^ (value + 0x9e3779b9U + (seed << 6U) + (seed >> 2U));
}

} // namespace

std::span<const QuantitySymbolCatalogEntry> quantitySymbolCatalog() {
  return catalog;
}

const QuantitySymbolCatalogEntry *
findQuantitySymbol(std::string_view exactCommand) {
  for (const auto &entry : catalog)
    if (entry.sourceCommand == exactCommand)
      return &entry;
  return nullptr;
}

const QuantitySymbolCatalogEntry *findQuantitySymbol(QuantitySymbolId id) {
  for (const auto &entry : catalog)
    if (entry.id == id)
      return &entry;
  return nullptr;
}

LexicalNameKey LexicalNameKey::ordinary(std::string_view spelling) {
  return LexicalNameKey{Kind::Ordinary, std::string{spelling}, std::nullopt};
}

LexicalNameKey LexicalNameKey::quantityName(QuantityName name) {
  return LexicalNameKey{Kind::Quantity, {}, std::move(name)};
}

std::size_t LexicalNameKeyHash::operator()(const LexicalNameKey &key) const {
  std::size_t hash = std::hash<unsigned>{}(static_cast<unsigned>(key.kind));
  if (key.kind == LexicalNameKey::Kind::Ordinary)
    return combine(hash, std::hash<std::string>{}(key.ordinarySpelling));
  if (!key.quantity.has_value())
    return hash;
  const auto &name = *key.quantity;
  hash =
      combine(hash, std::hash<unsigned>{}(static_cast<unsigned>(name.symbol)));
  if (name.identityLabel.has_value())
    hash = combine(hash, std::hash<std::string>{}(name.identityLabel->digits));
  return hash;
}

} // namespace dualj::source
