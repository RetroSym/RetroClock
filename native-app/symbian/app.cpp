// app: see app.h
#include <eikstart.h>
#include <eikenv.h>
#include <eikbtgpc.h>
#include <avkon.hrh>
#include <aknutils.h>
#include "app.h"
#include "app.hrh"
#include "clockview.h"
#include "ui_log.h"

// CAknAppUiBase::EAknTouchCompatibleFlag of S60 5.0+ (not in the 3.2 SDK):
// without it Symbian^3/Belle may run the app in touch compatibility mode.
const TInt KAknTouchCompatibleFlag = 0x00800000;

CApaDocument* CRcApplication::CreateDocumentL() { return new (ELeave) CRcDocument(*this); }
TUid CRcApplication::AppDllUid() const { return KUidRetroClock; }
CEikAppUi* CRcDocument::CreateAppUiL() { return new (ELeave) CRcAppUi; }

void CRcAppUi::ConstructL()
    {
    BaseConstructL(EAknEnableSkin | EAppOrientationPortrait | KAknTouchCompatibleFlag);
    UiLogOpen();
    TBuf<16> ver;
    ver.Copy(_L8(RC_VERSION));
    UiLog(_L("RetroClock %S start"), &ver);
    TRAPD(err, ConstructPartsL());
    if (err != KErrNone)
        {
        UiLog(_L("boot: FAILED %d"), err);
        User::Leave(err);
        }
    }

void CRcAppUi::ConstructPartsL()
    {
    if (StatusPane()) StatusPane()->MakeVisible(EFalse);
    if (Cba()) Cba()->MakeVisible(EFalse);
    UiLog(_L("boot: view"));
    iView = CClockView::NewL(iEikonEnv->FsSession());
    AddToStackL(iView);
    iHb = CPeriodic::NewL(CActive::EPriorityStandard);
    iHb->Start(1000000, 1000000, TCallBack(HeartbeatCb, this));
    UiWatchdogStart();
    HB_STAGE("started");
    }

TInt CRcAppUi::HeartbeatCb(TAny* /*aSelf*/)
    {
    gHbBeat++;
    return 0;
    }

CRcAppUi::~CRcAppUi()
    {
    delete iHb;
    UiWatchdogStop();
    if (iView) RemoveFromStack(iView);
    delete iView;
    UiLog(_L("exit"));
    UiLogClose();
    }

void CRcAppUi::HandleCommandL(TInt aCommand)
    {
    switch (aCommand)
        {
    case EEikCmdExit:
    case EAknSoftkeyExit:
    case EAknCmdExit:
        Exit();
        break;
    default:
        break;
        }
    }

void CRcAppUi::HandleForegroundEventL(TBool aForeground)
    {
    CAknAppUi::HandleForegroundEventL(aForeground);
    UiLog(_L("foreground %d"), aForeground);
    if (iView) iView->SetForeground(aForeground);
    }

LOCAL_C CApaApplication* NewApplication() { return new CRcApplication; }
GLDEF_C TInt E32Main() { return EikStart::RunApplication(NewApplication); }
