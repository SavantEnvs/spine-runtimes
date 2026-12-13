// Precondition for SkeletonJson::readSkeletonData(const char *).
//
// spine::Json::Json(const char *) ends with `assert(value)` on the result of its top-level parse
// (spine-cpp/src/spine/Json.cpp:120): the library's contract is that the caller passes text its
// parser accepts, and any other text aborts (the release build instead returns a partial tree).
// Without this check, every malformed input — including the empty one — aborts at the same line,
// and the fuzzer never gets past it. This function answers "would spine's parser accept this?" by
// mirroring Json::skip/parseValue/parseString/parseNumber/parseArray/parseObject exactly, without
// building a tree. Wherever spine's own behaviour is undefined (a backslash before the terminating
// NUL, a \u escape that reads past it through sscanf, very deep nesting), it returns true and lets
// the library run, so those library bugs stay reachable.
#pragma once
#include <string.h>

namespace json_precheck {
	static bool undefinedAhead;

	static const char *skip(const char *p) {
		while (p && *p && (unsigned char) *p <= 32) p++;
		return p;
	}

	static const char *value(const char *p, int depth);

	static const char *string(const char *p) {
		if (*p != '"') return nullptr;
		p++;
		while (*p != '"' && *p) {
			if (*p != '\\') {
				p++;
				continue;
			}
			p++;
			if (*p == 0 || *p == 'u') {// spine steps past the NUL / parses with sscanf
				undefinedAhead = true;
				return nullptr;
			}
			p++;
		}
		if (*p == '"') p++;
		return p;
	}

	static const char *number(const char *p) {
		if (*p == '-') p++;
		while (*p >= '0' && *p <= '9') p++;
		if (*p == '.') {
			p++;
			while (*p >= '0' && *p <= '9') p++;
		}
		if (*p == 'e' || *p == 'E') {
			p++;
			if (*p == '-' || *p == '+') p++;
			while (*p >= '0' && *p <= '9') p++;
		}
		return p;// always moved: the caller only gets here on '-' or a digit
	}

	static const char *array(const char *p, int depth) {
		p = skip(p + 1);
		if (*p == ']') return p + 1;
		p = skip(value(skip(p), depth + 1));
		if (!p) return nullptr;
		while (*p == ',') {
			p = skip(value(skip(p + 1), depth + 1));
			if (!p) return nullptr;
		}
		return *p == ']' ? p + 1 : nullptr;
	}

	static const char *object(const char *p, int depth) {
		p = skip(p + 1);
		if (*p == '}') return p + 1;
		p = skip(string(skip(p)));
		if (!p || *p != ':') return nullptr;
		p = skip(value(skip(p + 1), depth + 1));
		if (!p) return nullptr;
		while (*p == ',') {
			p = skip(string(skip(p + 1)));
			if (!p || *p != ':') return nullptr;
			p = skip(value(skip(p + 1), depth + 1));
			if (!p) return nullptr;
		}
		return *p == '}' ? p + 1 : nullptr;
	}

	static const char *value(const char *p, int depth) {
		if (undefinedAhead || !p) return nullptr;
		if (depth > 20000) {// spine recurses without a limit; let it
			undefinedAhead = true;
			return nullptr;
		}
		switch (*p) {
			case 'n':
				return strncmp(p + 1, "ull", 3) ? nullptr : p + 4;
			case 'f':
				return strncmp(p + 1, "alse", 4) ? nullptr : p + 5;
			case 't':
				return strncmp(p + 1, "rue", 3) ? nullptr : p + 4;
			case '"':
				return string(p);
			case '[':
				return array(p, depth);
			case '{':
				return object(p, depth);
			case '-':
			case '0': case '1': case '2': case '3': case '4':
			case '5': case '6': case '7': case '8': case '9':
				return number(p);
			default:
				return nullptr;
		}
	}

	// True when spine's Json parser would accept `text` (NUL-terminated) or its behaviour is undefined.
	static bool accepted(const char *text) {
		undefinedAhead = false;
		const char *end = value(skip(text), 0);
		return end != nullptr || undefinedAhead;
	}
}// namespace json_precheck
