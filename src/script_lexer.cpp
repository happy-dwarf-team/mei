#include "script_lexer.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "symbols.gen.hpp"

#include "localisation.hpp"
#include "native_legacy_import.hpp"
#include "native_script_bom.hpp"

namespace unicode_patch {

namespace {

using eu4unicode::NativeScriptLexer;

anvil::HookOf<sym::construct_script_file> g_file;
anvil::HookOf<sym::construct_script_file_mode> g_file_mode;
anvil::HookOf<sym::construct_script_stream> g_stream;
anvil::HookOf<sym::read_legacy_script_token> g_script_token;
anvil::HookOf<sym::read_legacy_binary_token> g_binary_token;

void* skip_signature(void* lexer) noexcept {
    set_signed_lexer(lexer, eu4unicode::consume_script_bom(static_cast<NativeScriptLexer*>(lexer)->input));
    return lexer;
}
void* construct_file(void* lexer, void* path) noexcept { return skip_signature(g_file.next(lexer, path)); }
void* construct_file_mode(void* lexer, void* path, int mode) noexcept {
    return skip_signature(g_file_mode.next(lexer, path, mode));
}
void* construct_stream(void* lexer, void* input, bool own_input) noexcept {
    return skip_signature(g_stream.next(lexer, input, own_input));
}

// The original rejects a token with a damaged escape: it empties the token and tells the game that
// the text ended, so an army of a save lost its name. Here the token keeps what cannot be read.
template <bool (*Convert)(NativeScriptLexer*) noexcept> void convert_token(NativeScriptLexer* lexer) noexcept {
    char source[sizeof lexer->text];
    std::memcpy(source, lexer->text, sizeof source);
    if (Convert(lexer)) return;
    std::memcpy(lexer->text, source, sizeof source);
    const auto* end = std::find(source, source + sizeof source, '\0');
    try {
        const auto text = decode_readable_escapes({source, static_cast<std::size_t>(end - source)});
        if (text.size() < sizeof lexer->text) std::memcpy(lexer->text, text.c_str(), text.size() + 1);
    } catch (...) {
        // The token stays as the game read it.
    }
}

// The token of a file with a UTF-8 signature, whose escapes were saved as UTF-8 with the rest of it
// (decode_utf8_escapes). The original takes every script's escapes as bytes.
bool convert_utf8_token(NativeScriptLexer* lexer) noexcept {
    // As the original's import: quoted and unquoted text.
    if (!signed_lexer(lexer) || (lexer->token_type != 2 && lexer->token_type != 15)) return false;
    const auto* end = std::find(lexer->text, lexer->text + sizeof lexer->text, '\0');
    try {
        const auto text = decode_utf8_escapes({lexer->text, static_cast<std::size_t>(end - lexer->text)});
        if (!text || text->size() >= sizeof lexer->text) return false;
        std::memcpy(lexer->text, text->c_str(), text->size() + 1);
    } catch (...) {
        return false;
    }
    count_utf8_token();
    return true;
}

int read_script_token(void* raw) noexcept {
    const int result = g_script_token.next(raw);
    auto* lexer = static_cast<NativeScriptLexer*>(raw);
    if (result && token_has_legacy_escape(lexer->text, sizeof lexer->text) && !convert_utf8_token(lexer))
        convert_token<eu4unicode::convert_legacy_script_token>(lexer);
    return result;
}
int read_binary_token(void* raw) noexcept {
    const int result = g_binary_token.next(raw);
    auto* lexer = static_cast<NativeScriptLexer*>(raw);
    if (result && token_has_legacy_escape(lexer->text, sizeof lexer->text))
        convert_token<eu4unicode::convert_legacy_binary_token>(lexer);
    return result;
}

}  // namespace

std::size_t load_script_lexer(anvil::Host& host) {
    host.hook(g_file, sym::construct_script_file, construct_file);
    host.hook(g_file_mode, sym::construct_script_file_mode, construct_file_mode);
    host.hook(g_stream, sym::construct_script_stream, construct_stream);
    host.hook(g_script_token, sym::read_legacy_script_token, read_script_token);
    host.hook(g_binary_token, sym::read_legacy_binary_token, read_binary_token);
    host.subscribe("anvil-game.ready", [] { anvil::Host{}.info("{}", lexer_summary()); });
    // A session's save has been read.
    host.subscribe("anvil-game.session", [] { anvil::Host{}.info("{}", lexer_summary()); });
    return 5;
}

}  // namespace unicode_patch
