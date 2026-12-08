#include "command_parser.h"

#include <string.h>

#define COMMAND_FRAME_CONTENT_SIZE 16U

typedef enum
{
  PARSER_WAIT_START = 0U,
  PARSER_RECEIVING
} ParserState;

static ParserState parser_state = PARSER_WAIT_START;
static char parser_frame[COMMAND_FRAME_CONTENT_SIZE];
static uint8_t parser_index;

void CommandParser_Reset(void)
{
  parser_state = PARSER_WAIT_START;
  parser_index = 0U;
}

CommandType CommandParser_PushByte(uint8_t byte)
{
  if (byte == (uint8_t)'!')
  {
    parser_state = PARSER_RECEIVING;
    parser_index = 0U;
    return COMMAND_NONE;
  }

  if (parser_state != PARSER_RECEIVING)
  {
    return COMMAND_NONE;
  }

  if (byte == (uint8_t)'#')
  {
    CommandType command = COMMAND_NONE;

    parser_frame[parser_index] = '\0';
    parser_state = PARSER_WAIT_START;
    parser_index = 0U;

    if (strcmp(parser_frame, "RST") == 0)
    {
      command = COMMAND_RST;
    }
    else if (strcmp(parser_frame, "OK") == 0)
    {
      command = COMMAND_OK;
    }

    return command;
  }

  if (parser_index < (COMMAND_FRAME_CONTENT_SIZE - 1U))
  {
    parser_frame[parser_index++] = (char)byte;
  }
  else
  {
    /* Discard an overlong frame; the next '!' starts a fresh one. */
    CommandParser_Reset();
  }

  return COMMAND_NONE;
}