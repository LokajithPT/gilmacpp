#ifndef FUNS_H
#define FUNS_H

#include <fstream>
#include <iomanip>
#include <ios>
#include <iostream>
#include <openssl/evp.h>
#include <sstream>
#include <string>

std::string hasher(const std::string &filepath) {
  std::ifstream file(filepath, std::ios::binary);

  if (!file) {
    return "";
  }

  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);

  char buffer[4096];
  while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
    if (file.gcount() > 0) {
      EVP_DigestUpdate(ctx, buffer, file.gcount());
    }

    if (!file)
      break;
  }
  unsigned char hash[EVP_MAX_MD_SIZE];
  unsigned int lenghtofHash = 0;
  EVP_DigestFinal_ex(ctx, hash, &lenghtofHash);

  EVP_MD_CTX_free(ctx);

  std::stringstream ss;

  for (unsigned int i = 0; i < lenghtofHash; i++) {
    ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
  }

  return ss.str();
}

#endif
