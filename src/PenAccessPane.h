// SPDX-License-Identifier: GPL-2.0-only
// Shared AppKit rows. The owning controller reads permissions and handles actions.
@interface PenAccessPane : NSStackView
@property NSTextField *device, *deviceDot, *hint;
@property NSArray<NSTextField *> *dots;
@property NSArray<NSButton *> *actions;
- (instancetype)initWithOwner:(id)owner;
- (void)renderRequired:(unsigned)required missing:(unsigned)missing restricted:(BOOL)restricted;
- (void)renderConnection:(BOOL)connected;
@end

@implementation PenAccessPane
static NSStackView *accessRow(NSArray *items, CGFloat height) {
    NSStackView *row=[NSStackView stackViewWithViews:items];
    row.alignment=NSLayoutAttributeCenterY;
    row.spacing=10;
    [row.widthAnchor constraintEqualToConstant:548].active=YES;
    [row.heightAnchor constraintEqualToConstant:height].active=YES;
    return row;
}
static NSTextField *accessDot(void) {
    NSTextField *dot=[NSTextField labelWithString:@"●"];
    dot.font=[NSFont systemFontOfSize:12];
    dot.accessibilityElement=NO;
    return dot;
}
- (instancetype)initWithOwner:(id)owner {
    if (!(self=[super initWithFrame:NSZeroRect])) return nil;
    self.orientation=NSUserInterfaceLayoutOrientationVertical;
    self.alignment=NSLayoutAttributeLeading;
    self.edgeInsets=NSEdgeInsetsMake(12,29,12,29);
    self.spacing=11;
    [self addArrangedSubview:panelLabel(@"设备状态",14,YES)];
    _deviceDot=accessDot();
    _device=[NSTextField labelWithString:@""];
    [self renderConnection:NO];
    [self addArrangedSubview:accessRow(@[_deviceDot,_device,[NSView new]],26)];
    NSBox *line=[NSBox new];line.boxType=NSBoxSeparator;
    [line.widthAnchor constraintEqualToConstant:548].active=YES;
    [self addArrangedSubview:line];
    [self addArrangedSubview:panelLabel(@"权限检查",14,YES)];
    NSArray *names=@[@"蓝牙",@"输入监控",@"设备控制和数据访问"];
    NSArray *details=@[@"连接触控笔",@"读取笔压与按键",@"发送鼠标点击和快捷键"];
    NSArray *flags=@[@(PenBluetooth),@(PenListen),@(PenPost)];
    NSMutableArray *dots=[NSMutableArray array], *buttons=[NSMutableArray array];
    for (NSUInteger i=0;i<names.count;i++) {
        NSTextField *dot=accessDot();
        NSTextField *name=[NSTextField labelWithString:names[i]];
        [name.widthAnchor constraintEqualToConstant:146].active=YES;
        NSTextField *detail=[NSTextField labelWithString:details[i]];
        detail.textColor=NSColor.secondaryLabelColor;
        detail.font=[NSFont systemFontOfSize:12];
        NSButton *action=[NSButton buttonWithTitle:@"前往开启" target:owner action:@selector(requestPenAccess:)];
        action.tag=[flags[i] integerValue];
        [action.widthAnchor constraintEqualToConstant:104].active=YES;
        [self addArrangedSubview:accessRow(@[dot,name,detail,[NSView new],action],36)];
        [dots addObject:dot];[buttons addObject:action];
    }
    _dots=dots;_actions=buttons;
    _hint=panelLabel(@"",12,NO);_hint.textColor=NSColor.secondaryLabelColor;
    [self addArrangedSubview:_hint];
    NSButton *check=[NSButton buttonWithTitle:@"重新检查权限" target:owner action:@selector(recheckAccess:)];
    NSButton *start=[NSButton buttonWithTitle:@"开始使用" target:owner action:@selector(startUsingPen:)];
    start.bezelStyle=NSBezelStyleRounded;
    start.controlSize=NSControlSizeLarge;
    start.bezelColor=NSColor.controlAccentColor;
    [start.widthAnchor constraintEqualToConstant:112].active=YES;
    [self addArrangedSubview:accessRow(@[check,[NSView new],start],36)];
    return self;
}
- (void)renderConnection:(BOOL)connected {
    _deviceDot.textColor=connected ? NSColor.systemGreenColor : NSColor.secondaryLabelColor;
    panelText(_device,connected ? @"Xiaomi Focus Pen 已连接" : @"Xiaomi Focus Pen 未连接");
}
- (void)renderRequired:(unsigned)required missing:(unsigned)missing restricted:(BOOL)restricted {
    NSArray *names=@[@"蓝牙",@"输入监控",@"设备控制和数据访问"];
    for (NSUInteger i=0;i<_actions.count;i++) {
        NSButton *action=_actions[i];
        BOOL needed=(required & action.tag)!=0;
        BOOL grant=needed && !(missing & action.tag);
        BOOL blocked=restricted && action.tag==PenBluetooth;
        _dots[i].textColor=!needed ? NSColor.secondaryLabelColor :
            grant ? NSColor.systemGreenColor : NSColor.systemOrangeColor;
        action.enabled=needed && !grant && !blocked;
        action.bordered=action.enabled;
        action.title=!needed ? @"无需开启" : grant ? @"已允许" : blocked ? @"系统限制" : @"前往开启";
        action.accessibilityLabel=[NSString stringWithFormat:@"%@，%@",names[i],action.title];
    }
}
@end
