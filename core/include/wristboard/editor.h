// Wristboard editor abstraction: the keyboard controller talks to either the
// Tizen IME client (ime_commit_string) or the Lab demo's in-memory buffer.
#pragma once

#include <string>

namespace wristboard {

class Editor {
 public:
  virtual ~Editor() = default;

  // Inserts `text` at the cursor position.
  virtual void commit(const std::string& text) = 0;

  // Deletes up to `count` characters before the cursor.
  virtual void delete_backward(int count) = 0;

  // Text preceding the cursor (at least the current word; more is better for
  // preview and double-space detection). Must be valid UTF-8.
  virtual std::string text_before_cursor() const = 0;

  // Enter / send / done action.
  virtual void send_enter() = 0;

  // Collapse / hide the keyboard (the "<" toolbar chip).
  virtual void hide() {}

  // Optional: called whenever the keyboard wants to inform the host (e.g. a
  // "voice input unavailable" notice is shown on-screen instead, so no-op).
  virtual void notify(const std::string& /*message*/) {}
};

}  // namespace wristboard
