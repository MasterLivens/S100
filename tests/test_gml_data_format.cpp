#include "s100/gml_data_format.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      std::exit(1);                                                               \
    }                                                                             \
  } while (0)

namespace {

bool has_diag(const s100::GmlDatasetReport& r, const std::string& code) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code) return true;
  }
  return false;
}

std::string make_valid_base_gml() {
  return R"XML(<?xml version="1.0" encoding="UTF-8"?>
<S127:Dataset xmlns:S127="http://www.iho.int/S127/2.0"
              xmlns:S100="http://www.iho.int/s100gml/5.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              xmlns:xlink="http://www.w3.org/1999/xlink"
              gml:id="DS127_001">
  <S100:DatasetIdentificationInformation>
    <S100:encodingSpecification>S-100 Part 10b</S100:encodingSpecification>
    <S100:encodingSpecificationEdition>1.0</S100:encodingSpecificationEdition>
    <S100:productIdentifier>S-127</S100:productIdentifier>
    <S100:productEdition>2.0.0</S100:productEdition>
    <S100:applicationProfile>1</S100:applicationProfile>
    <S100:datasetFileIdentifier>127AA00DS0001.GML</S100:datasetFileIdentifier>
    <S100:datasetTitle>Singapore Strait Marine Traffic Management</S100:datasetTitle>
    <S100:datasetReferenceDate>2026-12-24</S100:datasetReferenceDate>
    <S100:datasetLanguage>eng</S100:datasetLanguage>
    <S100:datasetAbstract>Base S-127 dataset for unit test</S100:datasetAbstract>
    <S100:datasetTopicCategory>oceans</S100:datasetTopicCategory>
    <S100:datasetTopicCategory>transportation</S100:datasetTopicCategory>
    <S100:datasetPurpose>Base</S100:datasetPurpose>
    <S100:updateNumber>0</S100:updateNumber>
  </S100:DatasetIdentificationInformation>
  <gml:boundedBy>
    <gml:Envelope srsName="http://www.opengis.net/def/crs/EPSG/0/4326" srsDimension="2">
      <gml:lowerCorner>1.10 103.60</gml:lowerCorner>
      <gml:upperCorner>1.40 104.10</gml:upperCorner>
    </gml:Envelope>
  </gml:boundedBy>
  <S127:imember>
    <S127:Authority gml:id="INFO_AUTH_1">
      <S127:categoryOfAuthority>2</S127:categoryOfAuthority>
      <S127:featureName>
        <S127:name>MPA Singapore</S127:name>
      </S127:featureName>
    </S127:Authority>
  </S127:imember>
  <S127:members>
    <S100:Curve gml:id="SP_CURVE_1">
      <gml:segments>
        <gml:LineStringSegment interpolation="linear">
          <gml:posList>1.20 103.70 1.25 103.85</gml:posList>
        </gml:LineStringSegment>
      </gml:segments>
    </S100:Curve>
    <S127:VesselTrafficServiceArea gml:id="FEAT_VTS_1">
      <S127:serviceName>VTIS Central</S127:serviceName>
      <S127:geometry scaleMinimum="50000" xlink:href="#SP_CURVE_1">
        <S100:Point gml:id="PT_INLINE_1">
          <gml:pos>1.22 103.80</gml:pos>
        </S100:Point>
      </S127:geometry>
      <S127:geometry xlink:href="#SP_CURVE_1">
        <S100:maskReference xlink:href="#SP_CURVE_1"/>
      </S127:geometry>
      <S127:theAuthority xlink:href="#INFO_AUTH_1"
                         xlink:role="http://www.iho.int/S127/roles/theAuthority"
                         xlink:arcrole="http://www.iho.int/S127/arcroles/authority">
        <S127:AuthorityAssociation gml:id="ASSOC_1">
          <S127:note>Primary authority</S127:note>
        </S127:AuthorityAssociation>
      </S127:theAuthority>
    </S127:VesselTrafficServiceArea>
  </S127:members>
</S127:Dataset>
)XML";
}

} // namespace

int main() {
  // 1) Valid Base S-127 GML (Level 1) + inline precedence + maskReference + scaleMinimum + GML 3.3 intermediate class
  {
    const auto r = s100::parse_and_validate_gml_dataset(make_valid_base_gml());
    CHECK(r.verdict == s100::GmlVerdict::Valid);
    CHECK(r.compliance_level == 1);
    CHECK(r.root_local_name == "Dataset");
    CHECK(r.identification.present);
    CHECK(r.identification.product_identifier == "S-127");
    CHECK(r.identification.dataset_purpose == "Base");
    CHECK(r.identification.update_number == 0);
    CHECK(r.envelope.present);
    CHECK(r.envelope.srs_dimension == 2);
    CHECK(r.feature_count == 1);
    CHECK(r.information_count == 1);
    CHECK(r.spatial_count == 1);
    CHECK(r.association_count == 1);
    CHECK(r.intermediate_association_class_count == 1);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 0);

    bool checked_vts = false;
    for (const auto& m : r.members) {
      if (m.gml_id == "FEAT_VTS_1") {
        checked_vts = true;
        CHECK(m.inline_geometry_count == 1); // Inline wins over xlink:href on first geometry
        CHECK(m.ref_geometry_count == 1);    // Second geometry is by-reference
        CHECK(m.scaled_geometry_count == 1);
        CHECK(m.masked_geometry_count == 1);
        CHECK(m.effective_srs_name == "http://www.opengis.net/def/crs/EPSG/0/4326");
        CHECK(m.associations.size() == 1);
        CHECK(m.associations[0].resolved);
        CHECK(m.associations[0].has_intermediate_class);
        CHECK(m.associations[0].intermediate_class_name == "AuthorityAssociation");
      }
    }
    CHECK(checked_vts);

    const std::string t1 = s100::format_gml_dataset_text(r);
    const std::string t2 = s100::format_gml_dataset_text(r);
    CHECK(t1 == t2);
    CHECK(t1.find("Verdict: VALID") != std::string::npos);
    CHECK(t1.find("ComplianceLevel: 1") != std::string::npos);
  }

  // 2) Valid Update GML + Compliance Level 2 (S100:ArcByCenterPoint & circularArc3Points)
  {
    const std::string xml = R"XML(<?xml version="1.0" encoding="UTF-8"?>
<S122:Dataset xmlns:S122="http://www.iho.int/S122/1.0"
              xmlns:S100="http://www.iho.int/s100gml/5.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              gml:id="DS122_UPD">
  <S100:DatasetIdentificationInformation>
    <S100:encodingSpecification>S-100 Part 10b</S100:encodingSpecification>
    <S100:encodingSpecificationEdition>1.0</S100:encodingSpecificationEdition>
    <S100:productIdentifier>S-122</S100:productIdentifier>
    <S100:productEdition>1.0.0</S100:productEdition>
    <S100:applicationProfile>2</S100:applicationProfile>
    <S100:datasetFileIdentifier>122AA00DS0001.001</S100:datasetFileIdentifier>
    <S100:datasetTitle>MPA Update 1</S100:datasetTitle>
    <S100:datasetReferenceDate>2026-12-24</S100:datasetReferenceDate>
    <S100:datasetLanguage>eng</S100:datasetLanguage>
    <S100:datasetTopicCategory>environment</S100:datasetTopicCategory>
    <S100:datasetPurpose>Update</S100:datasetPurpose>
    <S100:updateNumber>1</S100:updateNumber>
  </S100:DatasetIdentificationInformation>
  <gml:boundedBy>
    <gml:Envelope srsName="https://www.opengis.net/def/crs/EPSG/0/4326" srsDimension="2">
      <gml:lowerCorner>1.0 103.0</gml:lowerCorner>
      <gml:upperCorner>2.0 104.0</gml:upperCorner>
    </gml:Envelope>
  </gml:boundedBy>
  <S122:member>
    <S122:MarineProtectedArea gml:id="MPA_1">
      <S122:geometry>
        <S100:Curve gml:id="C_L2">
          <gml:segments>
            <S100:ArcByCenterPoint interpolation="circularArcCenterPointWithRadius">
              <gml:pos>1.2 103.8</gml:pos>
            </S100:ArcByCenterPoint>
          </gml:segments>
        </S100:Curve>
      </S122:geometry>
    </S122:MarineProtectedArea>
  </S122:member>
</S122:Dataset>
)XML";
    const auto r = s100::parse_and_validate_gml_dataset(xml);
    CHECK(r.verdict == s100::GmlVerdict::Valid);
    CHECK(r.compliance_level == 2);
    CHECK(r.identification.dataset_purpose == "Update");
    CHECK(r.identification.update_number == 1);
  }

  // 3) Warnings only: NonStandardSrsUri + MissingAssociationRole => Warning verdict
  {
    const std::string xml = R"XML(<?xml version="1.0" encoding="UTF-8"?>
<Dataset xmlns:gml="http://www.opengis.net/gml/3.2" xmlns:xlink="http://www.w3.org/1999/xlink">
  <DatasetIdentificationInformation>
    <encodingSpecification>S-100 Part 10b</encodingSpecification>
    <encodingSpecificationEdition>1.0</encodingSpecificationEdition>
    <productIdentifier>S-122</productIdentifier>
    <productEdition>1.0</productEdition>
    <applicationProfile>1</applicationProfile>
    <datasetFileIdentifier>122WARN.GML</datasetFileIdentifier>
    <datasetTitle>Warn Test</datasetTitle>
    <datasetReferenceDate>2026-12-24</datasetReferenceDate>
    <datasetLanguage>eng</datasetLanguage>
    <datasetTopicCategory>oceans</datasetTopicCategory>
    <datasetPurpose>Base</datasetPurpose>
    <updateNumber>0</updateNumber>
  </DatasetIdentificationInformation>
  <gml:boundedBy>
    <gml:Envelope srsName="EPSG:4326" srsDimension="2">
      <gml:lowerCorner>1.0 103.0</gml:lowerCorner>
      <gml:upperCorner>2.0 104.0</gml:upperCorner>
    </gml:Envelope>
  </gml:boundedBy>
  <imember><NauticalInfo gml:id="I1"><text>ok</text></NauticalInfo></imember>
  <member>
    <RestrictedArea gml:id="F1">
      <geometry><Point gml:id="P1"><pos>1.1 103.1</pos></Point></geometry>
      <theInfo xlink:href="#I1"/>
    </RestrictedArea>
  </member>
</Dataset>
)XML";
    const auto r = s100::parse_and_validate_gml_dataset(xml);
    CHECK(r.verdict == s100::GmlVerdict::Warning);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count >= 2);
    CHECK(has_diag(r, "NonStandardSrsUri"));
    CHECK(has_diag(r, "MissingAssociationRole"));
  }

  // 4) Invalid rules: DuplicateGmlId, UnresolvedReference, UnsupportedGmlConstruct,
  //    UpdateMetadataMismatch, MissingUpdateGmlId, ProhibitedTopicCategory,
  //    ReservedElementName, InvalidFileIdentifier, InvalidReferenceDate, InvalidLanguageCode, MissingSrsName
  {
    const std::string xml = R"XML(<?xml version="1.0" encoding="UTF-8"?>
<Dataset xmlns:gml="http://www.opengis.net/gml/3.2" xmlns:xlink="http://www.w3.org/1999/xlink">
  <DatasetIdentificationInformation>
    <encodingSpecification>S-100 Part 10b</encodingSpecification>
    <encodingSpecificationEdition>1.0</encodingSpecificationEdition>
    <productIdentifier>S-124</productIdentifier>
    <productEdition>1.0</productEdition>
    <applicationProfile>1</applicationProfile>
    <datasetFileIdentifier>bad/path.gml</datasetFileIdentifier>
    <datasetTitle>Invalid Combo</datasetTitle>
    <datasetReferenceDate>2026/12/24</datasetReferenceDate>
    <datasetLanguage>en</datasetLanguage>
    <datasetTopicCategory>extraTerrestrial</datasetTopicCategory>
    <datasetPurpose>Update</datasetPurpose>
    <updateNumber>0</updateNumber>
  </DatasetIdentificationInformation>
  <members>
    <geometry gml:id="DUP_1"/>
    <NavWarnPart gml:id="DUP_1">
      <geometry>
        <gml:CircleByCenterPoint gml:id="C_BAD">
          <gml:pos>1.0 103.0</gml:pos>
        </gml:CircleByCenterPoint>
      </geometry>
      <when><gml:TimeInstant gml:id="T1"/></when>
      <thePreamble xlink:href="#DOES_NOT_EXIST" xlink:role="r"/>
    </NavWarnPart>
    <NavWarnPart>
      <title>Missing gml:id in Update</title>
    </NavWarnPart>
  </members>
</Dataset>
)XML";
    const auto r = s100::parse_and_validate_gml_dataset(xml);
    CHECK(r.verdict == s100::GmlVerdict::Invalid);
    CHECK(has_diag(r, "DuplicateGmlId"));
    CHECK(has_diag(r, "UnresolvedReference"));
    CHECK(has_diag(r, "UnsupportedGmlConstruct"));
    CHECK(has_diag(r, "UpdateMetadataMismatch"));
    CHECK(has_diag(r, "MissingUpdateGmlId"));
    CHECK(has_diag(r, "ProhibitedTopicCategory"));
    CHECK(has_diag(r, "ReservedElementName"));
    CHECK(has_diag(r, "InvalidFileIdentifier"));
    CHECK(has_diag(r, "InvalidReferenceDate"));
    CHECK(has_diag(r, "InvalidLanguageCode"));
    CHECK(has_diag(r, "MissingSrsName"));
  }

  // 5) Malformed XML & Invalid root & missing file I/O
  {
    const auto r_bad = s100::parse_and_validate_gml_dataset("<Dataset><unclosed></Dataset>");
    CHECK(r_bad.verdict == s100::GmlVerdict::Invalid);
    CHECK(has_diag(r_bad, "XmlParseError"));

    const auto r_root = s100::parse_and_validate_gml_dataset("<NotDataset/>");
    CHECK(r_root.verdict == s100::GmlVerdict::Invalid);
    CHECK(has_diag(r_root, "InvalidRootElement"));

    const auto r_noid = s100::parse_and_validate_gml_dataset("<Dataset/>");
    CHECK(r_noid.verdict == s100::GmlVerdict::Invalid);
    CHECK(has_diag(r_noid, "MissingDatasetIdentification"));

    s100::GmlDatasetReport out;
    std::string io_err;
    CHECK(!s100::load_and_validate_gml_dataset("/nonexistent/path/to/missing.gml", &out, &io_err));
    CHECK(!io_err.empty());
  }

  std::printf("s100_gml_data_format: ALL CHECKS PASSED\n");
  return 0;
}
