#pragma once
#include "recovery.h"
#include "device_store.h"
#include "funding.h"
#include <mbedtls/ecp.h>
#include <mbedtls/sha256.h>

namespace recovery {
// Cashu NUT-00. Validate public compressed point candidates with mbedTLS.
// Only the even compressed Y goes to Clear402, never the secret or signature.
inline std::string proofId(const std::string &secret) {
  std::string msg="Secp256k1_HashToCurve_Cashu_"+secret;
  unsigned char seed[36]={}, x[32];
  if (mbedtls_sha256_ret((const unsigned char*)msg.data(),msg.size(),seed,0)) return {};
  mbedtls_ecp_group group;
  mbedtls_ecp_group_init(&group);
  mbedtls_ecp_point point;
  mbedtls_ecp_point_init(&point);
  mbedtls_mpi rhs, exponent;
  mbedtls_mpi_init(&rhs);
  mbedtls_mpi_init(&exponent);
  std::string id;
  // secp256k1 has p = 3 mod 4. Test the square root of x^3 + 7.
  if (!mbedtls_ecp_group_load(&group,MBEDTLS_ECP_DP_SECP256K1) &&
      !mbedtls_mpi_add_int(&exponent,&group.P,1) &&
      !mbedtls_mpi_shift_r(&exponent,2) && !mbedtls_mpi_lset(&point.Z,1)) {
    for (unsigned counter=0;counter<65536;++counter) {
      seed[32]=counter; seed[33]=counter>>8;
      if (mbedtls_sha256_ret(seed,sizeof(seed),x,0) ||
          mbedtls_mpi_read_binary(&point.X,x,sizeof(x)) ||
          mbedtls_mpi_mul_mpi(&rhs,&point.X,&point.X) ||
          mbedtls_mpi_mul_mpi(&rhs,&rhs,&point.X) ||
          mbedtls_mpi_add_int(&rhs,&rhs,7) ||
          mbedtls_mpi_mod_mpi(&rhs,&rhs,&group.P) ||
          mbedtls_mpi_exp_mod(&point.Y,&rhs,&exponent,&group.P,nullptr)) break;
      int rc=mbedtls_ecp_check_pubkey(&group,&point);
      if (rc==MBEDTLS_ERR_ECP_INVALID_KEY) continue;
      if (rc) break;
      id="02";
      for (unsigned char b:x) {
        id+="0123456789abcdef"[b>>4];
        id+="0123456789abcdef"[b&15];
      }
      break;
    }
  }
  mbedtls_mpi_free(&rhs);
  mbedtls_mpi_free(&exponent);
  mbedtls_ecp_point_free(&point);
  mbedtls_ecp_group_free(&group);
  return id;
}

inline bool check(const JsonDocument &doc,Plan &plan) {
  unsigned mask=0;
  if (!tender::restore(doc,mask) || !mask ||
      proofId("smartthing-test")!="0241ca3c79a4c9275fe9f32e3eafbe82f3d17f898ff3dcab1979741d5124594506") return false;
  Groups groups;
  for (size_t i=0;i<=reserves::list(doc).size();++i) {
    JsonVariantConst item=i?reserves::list(doc)[i-1]:doc.as<JsonVariantConst>();
    std::set<std::string> secrets;
    if (!device::validToken(item["token"],item["amount"],&secrets)) return false;
    groups.emplace_back();
    for (const auto &secret:secrets) {
      auto id=proofId(secret);
      if (id.size()!=66) return false;
      groups.back().push_back(id);
      delay(1);
    }
  }
  return checkGroups(doc,groups,plan,[](const char *path,JsonDocument &response,
                                       const JsonDocument *request) {
    return funding::call(path,response,request);
  });
}
}
