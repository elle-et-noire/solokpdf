struct AIChatTabState;
class EngineBase;

enum class AIChatAPIContext {
    Question,
    PDF
};

AIChatProvider* GetCustomAIProvider();
bool AIChatStartAPI(MainWindow*, Str input, Str model, AIChatAPIContext = AIChatAPIContext::Question,
                    AIChatTabState* = nullptr);
bool AIChatRunAPISync(Str message, Str& text, Str& error);
void AIChatCancelAPI(AIChatTabState* state);
#if !defined(SUMATRA_NG)
bool AIChatCanAttach(EngineBase* engine);
TempStr AIChatAPIIdentityTemp(Str model);
void AIChatRequestAPICancel(AIChatTabState* state);
#endif
void AIChatFinishAPI(AIChatTabState* state);
void AIChatResetAPI(AIChatTabState* state);
