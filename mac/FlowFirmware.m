#import "FlowFirmware.h"

// Source-only distribution: deliberately no transport, USB, DFU, catalog, or
// backup-file implementation. Every entry point is safe even when called
// directly, outside the Studio bridge, with arbitrary mode/device arguments.
NSString *FlowFirmwareUnavailableReason(void){
 return @"Firmware installation and recovery are unavailable in this source-only build. No firmware images are bundled and flashing is not authorized. You can still configure devices that already have compatible firmware.";
}
BOOL FlowFirmwareActionIsMutation(NSString *action){
 return [@[@"prepareKeyboard",@"restoreFirmware",@"restoreBackup",@"installOEM14",@"rollbackOEM14"] containsObject:action];
}
static void firmwareUnavailable(NSError **error){
 if(error)*error=[NSError errorWithDomain:@"Flow2Firmware" code:1 userInfo:@{NSLocalizedDescriptionKey:FlowFirmwareUnavailableReason()}];
}
NSArray<NSDictionary *> *FlowFirmwareDevices(void){return @[];}
NSDictionary *FlowFirmwareStatus(NSDictionary *device){
 (void)device;
 return @{@"sourceOnly":@YES,@"firmwareActionsAvailable":@NO,@"available":@NO,
          @"canPrepare":@NO,@"canRestore":@NO,@"canRestoreFactory":@NO,
          @"canInstallOEM14":@NO,@"canRollbackOEM14":@NO,
          @"wired":@NO,@"recovery":@NO,@"backupExists":@NO,
          @"message":FlowFirmwareUnavailableReason()};
}
NSDictionary *FlowFirmwareReadBackup(NSURL *url,NSError **error){
 (void)url;firmwareUnavailable(error);return nil;
}
NSDictionary *FlowFirmwarePrepare(NSDictionary *device,unsigned restoreMode,NSData *restoreImage,void (^progress)(NSDictionary *),NSError **error){
 (void)device;(void)restoreMode;(void)restoreImage;(void)progress;
 firmwareUnavailable(error);return nil;
}
