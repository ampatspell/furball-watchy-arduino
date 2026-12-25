#include "messages.h"
#include "../base/util.h"
#include "../message/message.h"
#include "../messages.h"

struct Messages {
  MessageRef message;
  int index;        // in s_messages (src/messages.h), of the current one
  int random_index; // in s_messages, of the last messages_get_random; -1 before the first
};

int messages_get_count(void) {
  return sizeof(s_messages) / sizeof(s_messages[0]);
}

const char *messages_get_random(MessagesRef messages) {
  if (!messages) {
    return NULL;
  }
  int count = messages_get_count();
  int index;
  if (count < 2 || messages->random_index < 0) {
    index = esp_random() % count;
  } else {
    index = esp_random() % (count - 1); // one of the others: skips over the last one
    if (index >= messages->random_index) {
      index++;
    }
  }
  messages->random_index = index;
  return s_messages[index];
}

const char *messages_get_text(int index) {
  if (index < 0 || index >= messages_get_count()) {
    return NULL;
  }
  return s_messages[index];
}

MessagesRef messages_init(MessagesOptions options) {
  GUARD_OPTIONS(options.display, "Messages needs a display");
  ALLOC_REF(MessagesRef, messages);
  messages->random_index = -1;

  messages->message = message_init(MessageOptions{
      .display = options.display,
      .overlay = options.overlay,
      .context = options.context,
  });
  GUARD_INIT(messages->message, messages_deinit, messages);

  return messages;
}

static void prv_show(MessagesRef messages) {
  LOG_INFO("Messages: %d of %d", messages->index + 1, messages_get_count());
  message_show(messages->message, messages_get_text(messages->index));
}

void messages_show(MessagesRef messages) {
  if (!messages) {
    return;
  }
  prv_show(messages);
}

void messages_next(MessagesRef messages) {
  if (!messages) {
    return;
  }
  messages->index = (messages->index + 1) % messages_get_count();
  prv_show(messages);
}

void messages_previous(MessagesRef messages) {
  if (!messages) {
    return;
  }
  int count = messages_get_count();
  messages->index = (messages->index + count - 1) % count;
  prv_show(messages);
}

void messages_draw(MessagesRef messages) {
  if (!messages) {
    return;
  }
  message_draw(messages->message);
}

void messages_deinit(MessagesRef messages) {
  if (!messages) {
    return;
  }
  message_deinit(messages->message);
  free(messages);
}
