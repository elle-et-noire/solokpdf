/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

struct Annotation;
struct StrVec;

// One condition from the annotation filter box.
struct AnnotMatchCond {
    AnnotMatchCond* next = nullptr;

    enum class Type {
        AuthorEqual,
        AuthorNotEqual,
        AnnotTypeEqual,
        AnnotTypeNotEqual,
        ContentMatches,
        HasContent,
        NoContent,
    };

    Type tp = Type::ContentMatches;
    AnnotationType annotType = AnnotationType::Unknown; // AnnotType* conditions
    Str s;                                              // the others

    ~AnnotMatchCond();
};

// A parsed filter. Owns its condition list.
struct AnnotMatchOpts {
    AnnotMatchCond* conds = nullptr;

    AnnotMatchOpts() = default;
    ~AnnotMatchOpts();
    void Reset();
    AnnotMatchOpts(const AnnotMatchOpts&) = delete;
    AnnotMatchOpts& operator=(const AnnotMatchOpts&) = delete;
};

bool ParseAnnotSearch(Str filter, AnnotMatchOpts& optsOut);
bool AnnotMatchesFields(Str author, Str contents, AnnotationType, const AnnotMatchOpts&);
bool AnnotMatchesFieldsQuote(Str author, Str contents, Str quote, AnnotationType, const AnnotMatchOpts&);
bool AnnotMatches(Annotation*, const AnnotMatchOpts&);
void AnnotSearchContentWords(const AnnotMatchOpts&, StrVec& wordsOut);
void AnnotSearchAddContentWord(AnnotMatchOpts&, Str word);
void SetAnnotFilter(AnnotMatchOpts& filter, StrVec& filterWords, Str text);

// The Annotations view's filter: the search box and the colors picked under it.
struct AnnotListFilter {
    AnnotMatchOpts match;
    // words to highlight; the ":" conditions are not among them
    StrVec words;
    // empty: every color
    Vec<Color> colors;
};

void SetAnnotListText(AnnotListFilter&, Str text);
Color AnnotListColor(Annotation*);
bool AnnotListHasColor(const AnnotListFilter&, Color);
void ToggleAnnotListColor(AnnotListFilter&, Color);
bool AnnotListMatches(const AnnotListFilter&, Annotation*, Str quote);
void SortAnnotsByPosition(Vec<Annotation*>&);
