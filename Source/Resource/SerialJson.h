#pragma once

#include "SerialArchive.h"

void WriteSerialJson(SerialNode& node, const json& value);
json ReadSerialJson(SerialNode& node);
