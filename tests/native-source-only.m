#import "../mac/FlowFirmware.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

// Any dictionary/URL/data access throws. Link ONLY Foundation and the firmware
// module: accidental transport/DFU dependencies must also fail at link time.
@interface PoisonInput : NSObject
@end
@implementation PoisonInput
- (id)objectForKeyedSubscript:(id)key{(void)key;[NSException raise:@"DeviceAccess" format:@"Firmware denial touched device"];return nil;}
- (BOOL)isFileURL{[NSException raise:@"FileAccess" format:@"Firmware denial touched file"];return NO;}
- (NSUInteger)length{[NSException raise:@"ImageAccess" format:@"Firmware denial touched image"];return 0;}
@end
int main(void){@autoreleasepool{
 PoisonInput *poison=[PoisonInput new];
 for(unsigned mode=0;mode<7;mode++){
  NSError *error=nil;__block BOOL progressCalled=NO;
  assert(FlowFirmwarePrepare((id)poison,mode,(id)poison,^(NSDictionary *step){(void)step;progressCalled=YES;},&error)==nil);
  assert(error&&error.code==1&&[error.localizedDescription containsString:@"not authorized"]&&!progressCalled);
 }
 assert(!FlowFirmwarePrepare(nil,UINT_MAX,nil,nil,NULL));
 NSError *error=nil;assert(!FlowFirmwareReadBackup((id)poison,&error)&&error);
 assert(!FlowFirmwareReadBackup(nil,NULL));
 NSDictionary *status=FlowFirmwareStatus((id)poison);
 assert([status[@"sourceOnly"]boolValue]&&![status[@"firmwareActionsAvailable"]boolValue]);
 for(NSString *key in @[@"available",@"canPrepare",@"canRestore",@"canRestoreFactory",@"canInstallOEM14",@"canRollbackOEM14",@"wired",@"recovery",@"backupExists"]){assert(status[key]&&![status[key]boolValue]);}
 assert([status[@"message"]containsString:@"configure devices"]);
 assert(FlowFirmwareDevices().count==0);
 for(NSString *action in @[@"prepareKeyboard",@"restoreFirmware",@"restoreBackup",@"installOEM14",@"rollbackOEM14"]){assert(FlowFirmwareActionIsMutation(action));}
 for(NSString *action in @[@"profile",@"setKey",@"saveMacros",@"capabilities",@"preparationStatus"]){assert(!FlowFirmwareActionIsMutation(action));}
 puts("Passed: source-only firmware entry points deny every mode before device/file/image access or progress; configuration actions remain outside the firmware denylist. No hardware accessed.");
}return 0;}
