#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import "economy_view.h"
#import "skirmish_view.h"
#include "active_frame_clock.hpp"
#include "data_pack.hpp"
#include "squad.hpp"
#include "rattan_directions.hpp"
#include "sld_decode.hpp"
#include <memory>

using namespace deche2;

@interface DEBoard : UIView
@property(nonatomic,copy) void (^report)(NSString *);
- (BOOL)loadGrid:(TerrainGrid)grid;
- (BOOL)loadPack:(deche2::DecodedTrialPack &)pack;
- (TerrainGrid)copyGrid;
- (void)advance:(unsigned)ticks;
- (void)halt;
- (void)selectAll;
- (void)centerOnUnit;
- (BOOL)setClip:(const std::vector<SldFrame> &)frames walking:(BOOL)walking;
- (void)animate:(double)dt;
@end

@implementation DEBoard {
    TerrainGrid _grid;
    std::optional<Squad> _squad;
    IsoCamera _camera;
    CGSize _previousSize;
    BOOL _recenter;
    NSArray<UIImage *> *_poses[2];
    std::vector<deche2::Point> _anchors[2];
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self=[super initWithFrame:frame])) {
        self.backgroundColor=[UIColor colorWithRed:.06 green:.09 blue:.11 alpha:1];
        self.contentMode=UIViewContentModeRedraw;
        self.multipleTouchEnabled=YES;
        self.accessibilityIdentifier=@"movement-board";
        _camera={{0,0},18,9,1};
        auto *tap=[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tap:)];
        auto *hold=[[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(toggleUnit:)];
        [tap requireGestureRecognizerToFail:hold];
        [self addGestureRecognizer:tap];
        [self addGestureRecognizer:hold];
        [self addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pan:)]];
        [self addGestureRecognizer:[[UIPinchGestureRecognizer alloc] initWithTarget:self action:@selector(pinch:)]];
    }
    return self;
}

- (BOOL)loadGrid:(TerrainGrid)grid {
    auto squad=Squad::create(grid,5);
    if (!squad) return NO;
    _grid=std::move(grid);
    _squad=std::move(squad);
    _camera.zoom=1;
    _recenter=YES;
    [self setNeedsLayout];
    [self setNeedsDisplay];
    return YES;
}

- (TerrainGrid)copyGrid { return _grid; }

- (void)layoutSubviews {
    [super layoutSubviews];
    CGSize size=self.bounds.size;
    if (_recenter && _squad && size.width>0 && size.height>0) {
        auto tile=_squad->units().front().movement.state().last_tile;
        _camera.origin={size.width/2-(tile.x-tile.y)*_camera.half_width*_camera.zoom,
                        size.height/2-(tile.x+tile.y+1)*_camera.half_height*_camera.zoom};
        _recenter=NO;
    } else {
        _camera.origin.x+=(size.width-_previousSize.width)/2;
        _camera.origin.y+=(size.height-_previousSize.height)/2;
    }
    _previousSize=size;
}

- (void)selectionChanged {
    [self setNeedsDisplay];
    if (self.report && _squad) self.report([NSString stringWithFormat:@"Đã chọn %u quân",_squad->count_selected()]);
}

- (void)tap:(UITapGestureRecognizer *)sender {
    if (!_squad || sender.state!=UIGestureRecognizerStateRecognized) return;
    const CGPoint point=[sender locationInView:self];
    if (const auto index=unit_at(*_squad,_camera,{point.x,point.y})) {
        _squad->select(*index,false);
        [self selectionChanged];
        return;
    }
    const auto tile=_camera.tile_at({point.x,point.y},_grid.width,_grid.height);
    const auto order=tile ? _squad->issue(_grid,*tile) : GroupOrder{GroupOrderStatus::outside,0};
    if (!self.report) return;
    switch (order.status) {
        case GroupOrderStatus::outside: self.report(@"Ngoài bản đồ"); break;
        case GroupOrderStatus::blocked: self.report(@"Ô này không đi được"); break;
        case GroupOrderStatus::nothing_selected: self.report(@"Hãy chọn quân trước"); break;
        case GroupOrderStatus::unreachable: self.report(@"Không có đường tới ô này"); break;
        case GroupOrderStatus::partial:
            self.report([NSString stringWithFormat:@"%u/%u quân nhận lệnh",order.accepted,_squad->count_selected()]);
            break;
        case GroupOrderStatus::accepted:
            self.report([NSString stringWithFormat:@"%u quân nhận lệnh",order.accepted]);
            break;
    }
}

- (void)toggleUnit:(UILongPressGestureRecognizer *)sender {
    if (!_squad || sender.state!=UIGestureRecognizerStateBegan) return;
    const CGPoint point=[sender locationInView:self];
    if (const auto index=unit_at(*_squad,_camera,{point.x,point.y})) {
        _squad->select(*index,true);
        [self selectionChanged];
    }
}

- (void)selectAll {
    if (!_squad) return;
    _squad->select_all();
    [self selectionChanged];
}

- (void)centerOnUnit {
    if(_squad && recenter_squad(_camera,*_squad,{self.bounds.size.width,self.bounds.size.height}))
        [self setNeedsDisplay];
}

- (void)pan:(UIPanGestureRecognizer *)sender {
    const auto d=[sender translationInView:self];
    _camera.origin.x+=d.x;
    _camera.origin.y+=d.y;
    [sender setTranslation:CGPointZero inView:self];
    [self setNeedsDisplay];
}

- (void)pinch:(UIPinchGestureRecognizer *)sender {
    const auto p=[sender locationInView:self];
    const double zoom=std::clamp(_camera.zoom*sender.scale,.45,3.);
    const double ratio=zoom/_camera.zoom;
    _camera.origin={p.x+(_camera.origin.x-p.x)*ratio,p.y+(_camera.origin.y-p.y)*ratio};
    _camera.zoom=zoom;
    sender.scale=1;
    [self setNeedsDisplay];
}

- (void)advance:(unsigned)ticks {
    if (!_squad || !ticks || !_squad->walking()) return;
    _squad->advance(ticks);
    [self setNeedsDisplay];
    if (!_squad->walking() && self.report) self.report(@"Đã dừng");
}

- (void)halt {
    if (!_squad) return;
    _squad->halt_selected();
    if (self.report) self.report(_squad->count_selected() ? @"Đã gửi lệnh dừng" : @"Chưa chọn quân");
}

static UIImage *makeSprite(const SldFrame &frame) {
    NSData *data=[NSData dataWithBytes:frame.pixels.data() length:frame.pixels.size()*sizeof(SldPixel)];
    CGDataProviderRef provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
    if (!provider) return nil;
    CGColorSpaceRef color=CGColorSpaceCreateDeviceRGB();
    if (!color) { CGDataProviderRelease(provider);return nil; }
    CGImageRef image=CGImageCreate(frame.width,frame.height,8,32,frame.width*4,color,
                                   kCGImageAlphaLast,provider,nullptr,false,kCGRenderingIntentDefault);
    CGColorSpaceRelease(color);
    CGDataProviderRelease(provider);
    if (!image) return nil;
    UIImage *sprite=[UIImage imageWithCGImage:image];
    CGImageRelease(image);
    return sprite;
}

static NSArray<UIImage *> *makeClip(const std::vector<SldFrame> &frames,
                                   std::vector<deche2::Point> &anchors) {
    if (frames.empty()) return nil;
    NSMutableArray<UIImage *> *images=[NSMutableArray arrayWithCapacity:frames.size()];
    anchors.reserve(frames.size());
    for (const auto &frame:frames) {
        UIImage *sprite=makeSprite(frame);
        if (!sprite) return nil;
        [images addObject:sprite];
        anchors.push_back({double(frame.anchor_x),double(frame.anchor_y)});
    }
    return [images copy];
}
- (BOOL)loadPack:(deche2::DecodedTrialPack &)pack {
    std::vector<deche2::Point> a,b;
    NSArray<UIImage *> *idle=makeClip(pack.idle,a);
    NSArray<UIImage *> *walk=makeClip(pack.walk,b);
    if (!idle||!walk||![self loadGrid:std::move(pack.grid)]) return NO;
    _poses[0]=idle;_anchors[0]=std::move(a);
    _poses[1]=walk;_anchors[1]=std::move(b);
    if (_squad) _squad->reset_animation();
    return YES;
}
- (BOOL)setClip:(const std::vector<SldFrame> &)frames walking:(BOOL)walking {
    std::vector<deche2::Point> anchors;
    NSArray<UIImage *> *images=makeClip(frames,anchors);
    if (!images) return NO;
    const int slot=walking?1:0;
    _poses[slot]=images;
    _anchors[slot]=std::move(anchors);
    if (_squad) _squad->reset_animation();
    [self setNeedsDisplay];
    return YES;
}

- (void)animate:(double)dt {
    if (!_squad || (!_poses[0] && !_poses[1])) return;
    _squad->animate(dt);
    [self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect {
    (void)rect;
    if (!_squad) return;
    CGContextRef context=UIGraphicsGetCurrentContext();
    if (!context) return;
    const CGSize s=self.bounds.size;
    const double dx=_camera.half_width*_camera.zoom, dy=_camera.half_height*_camera.zoom;
    const deche2::Point corners[]={{-dx,-dy},{s.width+dx,-dy},{-dx,s.height+dy},{s.width+dx,s.height+dy}};
    double xmin=512,ymin=512,xmax=0,ymax=0;
    for (deche2::Point p:corners) {
        const auto world=_camera.unproject(p);
        if (!world) return;
        xmin=std::min(xmin,world->x); xmax=std::max(xmax,world->x);
        ymin=std::min(ymin,world->y); ymax=std::max(ymax,world->y);
    }
    const int xa=int(std::clamp(std::floor(xmin),0.,double(_grid.width)));
    const int xb=int(std::clamp(std::ceil(xmax),0.,double(_grid.width)));
    const int ya=int(std::clamp(std::floor(ymin),0.,double(_grid.height)));
    const int yb=int(std::clamp(std::ceil(ymax),0.,double(_grid.height)));
    for (int y=ya;y<yb;++y) for (int x=xa;x<xb;++x) {
        const auto center=_camera.project(x+.5,y+.5);
        if (!center || center->x+dx<0 || center->y+dy<0 ||
            center->x-dx>s.width || center->y-dy>s.height) continue;
        const auto p=*center;
        CGContextBeginPath(context);
        CGContextMoveToPoint(context,p.x,p.y-dy);
        CGContextAddLineToPoint(context,p.x+dx,p.y);
        CGContextAddLineToPoint(context,p.x,p.y+dy);
        CGContextAddLineToPoint(context,p.x-dx,p.y);
        CGContextClosePath(context);
        if (_grid.mask[std::size_t(y)*_grid.width+x]) {
            const CGFloat shade=(x+y)%2 ? .04:0;
            CGContextSetRGBFillColor(context,.21+shade,.35+shade,.27+shade,1);
        } else {
            CGContextSetRGBFillColor(context,.13,.21,.29,1);
        }
        CGContextSetRGBStrokeColor(context,.08,.13,.13,1);
        CGContextSetLineWidth(context,.65);
        CGContextDrawPath(context,kCGPathFillStroke);
    }
    using Visible=std::pair<const SquadUnit *,deche2::Point>;
    std::vector<Visible> visible;
    for (const auto &u:_squad->units()) {
        const auto p=unit_screen_point(_camera,u);
        if (p) visible.emplace_back(&u,*p);
    }
    std::stable_sort(visible.begin(),visible.end(),[](const auto &a,const auto &b){return a.second.y<b.second.y;});
    for (const auto &[unit,p]:visible) {
        const double r=7*std::sqrt(_camera.zoom);
        if (unit->selected) {
            CGContextSetRGBStrokeColor(context,1,.86,.45,1);
            CGContextSetLineWidth(context,1.5);
            CGContextStrokeEllipseInRect(context,CGRectMake(p.x-r*1.5,p.y-r*.6,r*3,r*1.2));
        }
        const auto movement=unit->movement.state();
        int pose=movement.walking?1:0;
        if (!_poses[pose]) pose=1-pose;
        if (_poses[pose].count) {
            const bool directional=_poses[pose].count==rattan_samples_per_direction*rattan_directions.size();
            const auto index=directional
                ? rattan_frame_offset(movement.facing)+unit->animation.frame(rattan_samples_per_direction,rattan_frame_seconds(pose==1))
                : 0;
            const auto anchor=_anchors[pose][index];
            UIImage *sprite=_poses[pose][index];
            const double scale=.52*_camera.zoom;
            [sprite drawInRect:CGRectMake(p.x-anchor.x*scale,p.y-anchor.y*scale,
                                          sprite.size.width*scale,sprite.size.height*scale)];
            continue;
        }
        CGContextSetRGBFillColor(context,0,0,0,.55);
        CGContextFillEllipseInRect(context,CGRectMake(p.x-r*1.2,p.y-r*.45,r*2.4,r*.9));
        CGContextSetRGBFillColor(context,.96,.69,.31,1);
        CGContextFillEllipseInRect(context,CGRectMake(p.x-r,p.y-r*2,r*2,r*2));
    }
}
@end

@interface DEMovement : UIViewController <UIDocumentPickerDelegate>
@end

@implementation DEMovement {
    DEBoard *_board;
    UILabel *_status;
    CADisplayLink *_clock;
    deche2::ActiveFrameClock _frameClock;
    NSInteger _pickMode;
    NSUInteger _spriteRequest;
    BOOL _usingD2G;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor=[UIColor colorWithRed:.06 green:.09 blue:.11 alpha:1];
    _board=[[DEBoard alloc] initWithFrame:CGRectZero];
    _board.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:_board];

    _status=[UILabel new];
    _status.textColor=UIColor.whiteColor;
    _status.font=[UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
    _status.adjustsFontForContentSizeCategory=YES;
    _status.numberOfLines=0;
    _status.text=@"Chạm để chọn · Giữ để thêm quân";
    _status.accessibilityIdentifier=@"movement-status";
    __weak UILabel *status=_status;
    _board.report=^(NSString *message) { status.text=message; };

    UIButton *open=[UIButton buttonWithType:UIButtonTypeSystem];
    [open setTitle:@"Mở D2G" forState:UIControlStateNormal];
    [open addTarget:self action:@selector(openMap) forControlEvents:UIControlEventTouchUpInside];
    UIButton *sprite=[UIButton buttonWithType:UIButtonTypeSystem];
    [sprite setTitle:@"Mở SLD" forState:UIControlStateNormal];
    [sprite addTarget:self action:@selector(openSprite) forControlEvents:UIControlEventTouchUpInside];
    UIButton *stop=[UIButton buttonWithType:UIButtonTypeSystem];
    [stop setTitle:@"Dừng" forState:UIControlStateNormal];
    [stop addTarget:self action:@selector(stopUnit) forControlEvents:UIControlEventTouchUpInside];
    UIButton *all=[UIButton buttonWithType:UIButtonTypeSystem];
    [all setTitle:@"Chọn hết" forState:UIControlStateNormal];
    [all addTarget:self action:@selector(selectAllUnits) forControlEvents:UIControlEventTouchUpInside];
    UIStackView *actions=[[UIStackView alloc] initWithArrangedSubviews:@[open,sprite,all,stop]];
    actions.distribution=UIStackViewDistributionFillEqually;
    UIButton *center=[UIButton buttonWithType:UIButtonTypeSystem];
    [center setTitle:@"Về quân" forState:UIControlStateNormal];
    [center addTarget:self action:@selector(centerUnit) forControlEvents:UIControlEventTouchUpInside];
    UIButton *economy=[UIButton buttonWithType:UIButtonTypeSystem];
    [economy setTitle:@"Thử kinh tế" forState:UIControlStateNormal];
    [economy addTarget:self action:@selector(openEconomy) forControlEvents:UIControlEventTouchUpInside];
    UIButton *skirmish=[UIButton buttonWithType:UIButtonTypeSystem];
    [skirmish setTitle:@"Trận thử" forState:UIControlStateNormal];
    [skirmish addTarget:self action:@selector(openSkirmish) forControlEvents:UIControlEventTouchUpInside];
    UIButton *pack=[UIButton buttonWithType:UIButtonTypeSystem];
    [pack setTitle:@"Mở gói D2P" forState:UIControlStateNormal];
    [pack addTarget:self action:@selector(openPack) forControlEvents:UIControlEventTouchUpInside];
    pack.accessibilityIdentifier=@"movement-import-pack";
    UIStackView *extra=[[UIStackView alloc] initWithArrangedSubviews:@[center,economy,skirmish,pack]];
    extra.distribution=UIStackViewDistributionFillEqually;
    UIStackView *bar=[[UIStackView alloc] initWithArrangedSubviews:@[actions,extra,_status]];
    bar.axis=UILayoutConstraintAxisVertical;
    bar.spacing=4;
    bar.alignment=UIStackViewAlignmentFill;
    bar.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:bar];
    auto *safe=self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [bar.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:16],
        [bar.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-16],
        [bar.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [open.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [sprite.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [stop.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [all.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [center.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [economy.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [skirmish.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [pack.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [_board.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [_board.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [_board.topAnchor constraintEqualToAnchor:bar.bottomAnchor],
        [_board.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor]]];

    TerrainGrid demo{20,20,std::vector<std::uint8_t>(400,1)};
    for (unsigned y=2;y<18;++y) if (y!=11) demo.mask[y*20+12]=0;
    [_board loadGrid:std::move(demo)];
}

- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    if (!_clock) {
        _frameClock.reset();
        _clock=[CADisplayLink displayLinkWithTarget:self selector:@selector(frame:)];
        [_clock addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    }
}

- (void)viewWillDisappear:(BOOL)animated {
    [_clock invalidate];
    _clock=nil;
    [super viewWillDisappear:animated];
}

- (void)frame:(CADisplayLink *)link {
    const auto tick=_frameClock.sample(link.timestamp,UIApplication.sharedApplication.applicationState==UIApplicationStateActive);
    if(tick.ticks)[_board advance:tick.ticks];
    if(tick.elapsed>0)[_board animate:tick.elapsed];
}

- (void)centerUnit { [_board centerOnUnit]; }
- (void)openEconomy {
    DEEconomy *sheet=[DEEconomy new];
    sheet.modalPresentationStyle=UIModalPresentationFullScreen;
    [self presentViewController:sheet animated:YES completion:nil];
}

- (void)openSkirmish {
    DESkirmish *sheet=[DESkirmish new];
    if(_usingD2G && ![sheet useTerrain:[_board copyGrid]]) {
        _status.text=@"D2G mở được để thử di chuyển nhưng thiếu vùng đất nối liền cho trận thử.";
        return;
    }
    sheet.modalPresentationStyle=UIModalPresentationFullScreen;
    [self presentViewController:sheet animated:YES completion:nil];
}

- (void)stopUnit { [_board halt]; }
- (void)selectAllUnits { [_board selectAll]; }

- (void)openMap { [self openFile:0]; }
- (void)openPack { [self openFile:3]; }
- (void)openSprite {
    UIAlertController *choice=[UIAlertController alertControllerWithTitle:@"Hình quân"
        message:@"Chọn tệp SLD của tư thế cần thay." preferredStyle:UIAlertControllerStyleAlert];
    [choice addAction:[UIAlertAction actionWithTitle:@"Đứng" style:UIAlertActionStyleDefault
        handler:^(UIAlertAction *action) { (void)action; [self openFile:1]; }]];
    [choice addAction:[UIAlertAction actionWithTitle:@"Đi" style:UIAlertActionStyleDefault
        handler:^(UIAlertAction *action) { (void)action; [self openFile:2]; }]];
    [choice addAction:[UIAlertAction actionWithTitle:@"Hủy" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:choice animated:YES completion:nil];
}
- (void)openFile:(NSInteger)mode {
    _pickMode=mode;
    UIDocumentPickerViewController *picker=[[UIDocumentPickerViewController alloc]
        initForOpeningContentTypes:@[UTTypeData] asCopy:YES];
    picker.delegate=self;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    (void)controller;
    NSURL *url=urls.firstObject;
    if (!url) return;
    if (_pickMode==3) {
        const auto request=++_spriteRequest;
        _status.text=@"Đang đọc gói D2P…";
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
            @autoreleasepool {
                const BOOL access=[url startAccessingSecurityScopedResource];
                NSFileHandle *file=[NSFileHandle fileHandleForReadingFromURL:url error:nullptr];
                NSData *data=[file readDataUpToLength:max_data_pack+1 error:nullptr];
                [file closeFile];
                if(access)[url stopAccessingSecurityScopedResource];
                auto result=std::make_shared<std::optional<DecodedTrialPack>>(decode_trial_data_pack(
                    static_cast<const std::uint8_t *>(data.bytes),data.length));
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (self->_spriteRequest!=request)return;
                    if (*result && [self->_board loadPack:result->value()]) {
                        self->_usingD2G=YES;
                        self->_status.text=@"Đã mở địa hình và hình động cung mây";
                    } else self->_status.text=@"Gói D2P không hợp lệ hoặc thiếu dữ liệu";
                });
            }
        });
        return;
    }
    if (_pickMode) {
        const BOOL walking=_pickMode==2;
        const auto request=++_spriteRequest;
        _status.text=@"Đang đọc SLD…";
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
            const BOOL access=[url startAccessingSecurityScopedResource];
            std::optional<std::vector<SldFrame>> clip;
            NSNumber *size=nil;
            if ([url getResourceValue:&size forKey:NSURLFileSizeKey error:nullptr] &&
                size && size.unsignedLongLongValue<=32u*1024*1024 && url.fileSystemRepresentation) {
                const auto path=std::filesystem::path(url.fileSystemRepresentation);
                NSString *name=url.lastPathComponent.lowercaseString;
                const BOOL rattan=[name hasPrefix:@"u_arc_rattanarcher_"] &&
                    [name hasSuffix:walking ? @"walka_x1.sld" : @"idlea_x1.sld"];
                clip=rattan ? decode_sld_samples(path,rattan_samples(walking),true) : decode_sld_clip(path,0,1,true);
            }
            if (access) [url stopAccessingSecurityScopedResource];
            auto result=std::make_shared<std::optional<std::vector<SldFrame>>>(std::move(clip));
            dispatch_async(dispatch_get_main_queue(), ^{
                if (self->_spriteRequest!=request) return;
                if (*result && [self->_board setClip:result->value() walking:walking]) {
                    self->_status.text=result->value().size()>1 ?
                        (walking ? @"Đã mở 4 hướng đi" : @"Đã mở 4 hướng đứng") : @"Đã mở hình quân";
                } else self->_status.text=@"Không đọc được hình SLD";
            });
        });
        return;
    }
    ++_spriteRequest;
    const BOOL access=[url startAccessingSecurityScopedResource];
    NSFileHandle *file=[NSFileHandle fileHandleForReadingFromURL:url error:nullptr];
    NSData *bytes=[file readDataUpToLength:max_grid_bytes+1 error:nullptr];
    [file closeFile];
    if (access) [url stopAccessingSecurityScopedResource];
    auto grid=parse_terrain_grid(static_cast<const std::uint8_t *>(bytes.bytes),bytes.length);
    if (!grid || ![_board loadGrid:std::move(*grid)]) {
        _status.text=@"Tệp D2G không hợp lệ hoặc không có ô đi được";
        return;
    }
    _usingD2G=YES;
    _status.text=@"Đã mở bản đồ · Chạm để đi hoặc bấm Trận thử";
}
@end

@interface DESceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic,strong) UIWindow *window;
@end
@implementation DESceneDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
    (void)session; (void)options;
    if (![scene isKindOfClass:UIWindowScene.class]) return;
    self.window=[[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    self.window.rootViewController=[DEMovement new];
    [self.window makeKeyAndVisible];
}
@end

@interface DEAppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation DEAppDelegate
@end

int main(int argc,char **argv) {
    @autoreleasepool {
        return UIApplicationMain(argc,argv,nil,NSStringFromClass(DEAppDelegate.class));
    }
}
