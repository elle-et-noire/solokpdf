struct AIChatTabState;
class EngineBase;

AIChatProvider* GetCustomAIProvider();
bool AIChatStartAPI(MainWindow* win, Str input, Str model);
bool AIChatRunAPISync(Str message, Str& text, Str& error);
void AIChatCancelAPI(AIChatTabState* state);
#if !defined(SUMATRA_NG)
bool AIChatCanAttach(EngineBase* engine);
TempStr AIChatAPIIdentityTemp(Str model);
void AIChatRequestAPICancel(AIChatTabState* state);
#endif
void AIChatFinishAPI(AIChatTabState* state);
void AIChatResetAPI(AIChatTabState* state);
