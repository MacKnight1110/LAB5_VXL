#ifndef COMMAND_PARSER_H
#define COMMAND_PARSER_H

#include <stdint.h>

typedef enum
{
  COMMAND_NONE = 0U,
  COMMAND_RST,
  COMMAND_OK
} CommandType;

void CommandParser_Reset(void);
CommandType CommandParser_PushByte(uint8_t byte);

#endif /* COMMAND_PARSER_H */