// app: Avkon application shell for RetroClock (UID 0xE7A3D50C).
// Full screen (no status pane, no softkeys), portrait, touch compatible.
#ifndef RC_APP_H
#define RC_APP_H
#include <aknapp.h>
#include <akndoc.h>
#include <aknappui.h>

const TUid KUidRetroClock = { 0xE7A3D50C };
class CClockView;

class CRcApplication : public CAknApplication
    {
private:
    CApaDocument* CreateDocumentL();
    TUid AppDllUid() const;
    };

class CRcDocument : public CAknDocument
    {
public:
    CRcDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
private:
    CEikAppUi* CreateAppUiL();
    };

class CRcAppUi : public CAknAppUi
    {
public:
    void ConstructL();
    ~CRcAppUi();
private:
    void ConstructPartsL();
    void HandleCommandL(TInt aCommand);
    void HandleForegroundEventL(TBool aForeground);
    static TInt HeartbeatCb(TAny* aSelf);
    CPeriodic* iHb;                 // 1 s heartbeat for the watchdog
    CClockView* iView;
    };
#endif
