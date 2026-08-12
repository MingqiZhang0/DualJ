#ifndef DUALJ_SOURCE_QUANTITYSYMBOL_H
#define DUALJ_SOURCE_QUANTITYSYMBOL_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dualj::source {

// Stable, source-language IDs. Their order is part of the versioned v0
// catalog and is never derived from a hash table or renderer.
enum class QuantitySymbolId : std::uint16_t {
  Alpha = 1,
  Beta,
  GammaLower,
  DeltaLower,
  Epsilon,
  VarEpsilon,
  Zeta,
  Eta,
  ThetaLower,
  VarTheta,
  Iota,
  Kappa,
  VarKappa,
  LambdaLower,
  Mu,
  Nu,
  XiLower,
  PiLower,
  Rho,
  VarRho,
  SigmaLower,
  VarSigma,
  Tau,
  UpsilonLower,
  PhiLower,
  VarPhi,
  Chi,
  PsiLower,
  OmegaLower,
  Gamma,
  Delta,
  Theta,
  Lambda,
  Xi,
  Pi,
  Sigma,
  Upsilon,
  Phi,
  Psi,
  Omega,
  Hbar,
};

struct QuantitySymbolCatalogEntry {
  QuantitySymbolId id;
  std::string_view sourceCommand;
  std::string_view presentationCommand;
};

[[nodiscard]] std::span<const QuantitySymbolCatalogEntry>
quantitySymbolCatalog();

[[nodiscard]] const QuantitySymbolCatalogEntry *
findQuantitySymbol(std::string_view exactCommand);

[[nodiscard]] const QuantitySymbolCatalogEntry *
findQuantitySymbol(QuantitySymbolId id);

// Labels are kept as canonical decimal source digits rather than converted to
// a machine integer. This makes the source authority exact and prevents
// overflow for long, otherwise valid labels.
struct DecimalQuantityLabel {
  std::string digits;

  friend bool operator==(const DecimalQuantityLabel &,
                         const DecimalQuantityLabel &) = default;
};

struct QuantityName {
  QuantitySymbolId symbol;
  std::optional<DecimalQuantityLabel> identityLabel;

  friend bool operator==(const QuantityName &, const QuantityName &) = default;
};

enum class MathematicalSymbolUseKind : std::uint8_t {
  Variable,
  Element,
  Iteration,
};

struct LexicalNameKey {
  enum class Kind : std::uint8_t { Ordinary, Quantity };

  Kind kind = Kind::Ordinary;
  std::string ordinarySpelling;
  std::optional<QuantityName> quantity;

  [[nodiscard]] static LexicalNameKey ordinary(std::string_view spelling);
  [[nodiscard]] static LexicalNameKey quantityName(QuantityName name);

  friend bool operator==(const LexicalNameKey &,
                         const LexicalNameKey &) = default;
};

struct LexicalNameKeyHash {
  [[nodiscard]] std::size_t operator()(const LexicalNameKey &key) const;
};

} // namespace dualj::source

#endif // DUALJ_SOURCE_QUANTITYSYMBOL_H
