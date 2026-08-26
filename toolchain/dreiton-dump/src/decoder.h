#pragma once

#include "image/reader.h"

void PrintHeader(const Image::ImageView* image);
void PrintRelocations(const Image::ImageView* image);
void PrintLocals(const Image::ImageView* image);
void PrintLines(const Image::ImageView* image);
void PrintFunctions(const Image::ImageView* image);

void DumpConstants(const Image::ImageView* image);
void DumpFunctions(const Image::ImageView* image);
