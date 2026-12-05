// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <span>

namespace dome::detail {
enum class VrmMetaKind { Text, Lines, Choice, Flag, Thumbnail };
struct VrmMetaOption { const char *label, *value; };
struct VrmMetaField {
  const char *key, *label;
  VrmMetaKind kind = VrmMetaKind::Text;
  bool required = false;
  int rows = 1;
  std::span<const VrmMetaOption> options{};
};

inline std::span<const VrmMetaField> vrm_meta_fields(bool legacy) {
  using K = VrmMetaKind;
  static constexpr VrmMetaOption legacy_user[] = {{"Author only", "OnlyAuthor"},
      {"Separately licensed users", "ExplicitlyLicensedPerson"}, {"Everyone", "Everyone"}};
  static constexpr VrmMetaOption legacy_use[] = {{"Disallow", "Disallow"}, {"Allow", "Allow"}};
  static constexpr VrmMetaOption legacy_license[] = {{"Redistribution prohibited", "Redistribution_Prohibited"},
      {"CC0", "CC0"}, {"CC BY", "CC_BY"}, {"CC BY-NC", "CC_BY_NC"}, {"CC BY-SA", "CC_BY_SA"},
      {"CC BY-NC-SA", "CC_BY_NC_SA"}, {"CC BY-ND", "CC_BY_ND"}, {"CC BY-NC-ND", "CC_BY_NC_ND"}, {"Other", "Other"}};
  static constexpr VrmMetaOption permission[] = {{"Author only", "onlyAuthor"},
      {"Separately licensed users", "onlySeparatelyLicensedPerson"}, {"Everyone", "everyone"}};
  static constexpr VrmMetaOption commercial[] = {{"Personal nonprofit", "personalNonProfit"},
      {"Personal profit", "personalProfit"}, {"Corporations", "corporation"}};
  static constexpr VrmMetaOption credit[] = {{"Required", "required"}, {"Optional", "unnecessary"}};
  static constexpr VrmMetaOption modification[] = {{"Prohibited", "prohibited"}, {"Allowed", "allowModification"},
      {"Allow redistribution of edits", "allowModificationRedistribution"}};
  static constexpr VrmMetaField v0[] = {
      {"title", "Title", K::Text, true}, {"version", "Version"}, {"author", "Author", K::Text, true},
      {"contactInformation", "Contact"}, {"reference", "Reference", K::Text, false, 3},
      {"otherPermissionUrl", "Other permissions URL"}, {"otherLicenseUrl", "Other license URL"},
      {"texture", "Thumbnail image", K::Thumbnail}, {"allowedUserName", "Avatar use", K::Choice, false, 1, legacy_user},
      {"violentUssageName", "Violent content", K::Choice, false, 1, legacy_use},
      {"sexualUssageName", "Sexual content", K::Choice, false, 1, legacy_use},
      {"commercialUssageName", "Commercial use", K::Choice, false, 1, legacy_use},
      {"licenseName", "License", K::Choice, true, 1, legacy_license}};
  static constexpr VrmMetaField v1[] = {
      {"name", "Name", K::Text, true}, {"version", "Version"}, {"authors", "Authors", K::Lines, true, 3},
      {"copyrightInformation", "Copyright"}, {"contactInformation", "Contact"}, {"references", "References", K::Lines, false, 3},
      {"thirdPartyLicenses", "Third-party licenses", K::Text, false, 3}, {"licenseUrl", "VRM license URL", K::Text, true},
      {"otherLicenseUrl", "Other license URL"}, {"thumbnailImage", "Thumbnail image", K::Thumbnail},
      {"avatarPermission", "Avatar use", K::Choice, false, 1, permission},
      {"commercialUsage", "Commercial use", K::Choice, false, 1, commercial},
      {"creditNotation", "Credit", K::Choice, false, 1, credit},
      {"modification", "Modification", K::Choice, false, 1, modification},
      {"allowRedistribution", "Redistribution", K::Flag}, {"allowExcessivelyViolentUsage", "Violent content", K::Flag},
      {"allowExcessivelySexualUsage", "Sexual content", K::Flag},
      {"allowPoliticalOrReligiousUsage", "Political or religious use", K::Flag},
      {"allowAntisocialOrHateUsage", "Antisocial or hate content", K::Flag}};
  return legacy ? std::span<const VrmMetaField>(v0) : std::span<const VrmMetaField>(v1);
}
}
