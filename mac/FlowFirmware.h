#import <Foundation/Foundation.h>
// Source-only policy: mutation is always denied, before any I/O.
NSString *FlowFirmwareUnavailableReason(void);
BOOL FlowFirmwareActionIsMutation(NSString *action);
NSArray<NSDictionary *> *FlowFirmwareDevices(void);
NSDictionary *FlowFirmwareStatus(NSDictionary *device);
NSDictionary *FlowFirmwareReadBackup(NSURL *url,NSError **error);
NSDictionary *FlowFirmwarePrepare(NSDictionary *device,unsigned restoreMode,NSData *restoreImage,void (^progress)(NSDictionary *),NSError **error);
