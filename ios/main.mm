#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include "iso_controls.hpp"
#include "terrain_grid.hpp"

using namespace deche2;

@interface DEBoard : UIView
@property(nonatomic,copy) void (^report)(NSString *);
- (BOOL)loadGrid:(TerrainGrid)grid;
- (void)advance:(unsigned)ticks;
- (void)halt;
@end

@implementation DEBoard {
    TerrainGrid _grid;
    std::optional<UnitMotion> _unit;
    IsoCamera _camera;
    CGSize _previousSize;
    BOOL _recenter;
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self=[super initWithFrame:frame])) {
        self.backgroundColor=[UIColor colorWithRed:.06 green:.09 blue:.11 alpha:1];
        self.contentMode=UIViewContentModeRedraw;
        self.multipleTouchEnabled=YES;
        self.accessibilityIdentifier=@"movement-board";
        _camera={{0,0},18,9,1};
        [self addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tap:)]];
        [self addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pan:)]];
        [self addGestureRecognizer:[[UIPinchGestureRecognizer alloc] initWithTarget:self action:@selector(pinch:)]];
    }
    return self;
}

- (BOOL)loadGrid:(TerrainGrid)grid {
    auto spawn=center_spawn(grid);
    if (!spawn) return NO;
    _grid=std::move(grid);
    _unit.emplace(*spawn);
    _camera.zoom=1;
    _recenter=YES;
    [self setNeedsLayout];
    [self setNeedsDisplay];
    return YES;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    CGSize size=self.bounds.size;
    if (_recenter && _unit && size.width>0 && size.height>0) {
        auto tile=_unit->state().last_tile;
        _camera.origin={size.width/2-(tile.x-tile.y)*_camera.half_width*_camera.zoom,
                        size.height/2-(tile.x+tile.y+1)*_camera.half_height*_camera.zoom};
        _recenter=NO;
    } else {
        _camera.origin.x+=(size.width-_previousSize.width)/2;
        _camera.origin.y+=(size.height-_previousSize.height)/2;
    }
    _previousSize=size;
}

- (void)tap:(UITapGestureRecognizer *)sender {
    if (!_unit || sender.state!=UIGestureRecognizerStateRecognized) return;
    const auto p=[sender locationInView:self];
    const auto result=move_on_tap(*_unit,_camera,{p.x,p.y},_grid.width,_grid.height,_grid.mask,262144);
    if (self.report) {
        if (!result) self.report(@"Ngoài bản đồ");
        else if (*result!=RouteStatus::found) self.report(@"Không có đường tới ô này");
        else self.report(_unit->state().walking ? @"Đang di chuyển" : @"Đã đến đích");
    }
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
    if (!_unit || !ticks || !_unit->state().walking) return;
    _unit->tick(ticks);
    [self setNeedsDisplay];
    if (!_unit->state().walking && self.report) self.report(@"Đã dừng");
}

- (void)halt {
    if (_unit) _unit->stop();
    if (self.report) self.report(_unit && _unit->state().walking ? @"Đang dừng" : @"Đã dừng");
}

- (void)drawRect:(CGRect)rect {
    (void)rect;
    if (!_unit) return;
    CGContextRef context=UIGraphicsGetCurrentContext();
    if (!context) return;
    const CGSize s=self.bounds.size;
    const double dx=_camera.half_width*_camera.zoom, dy=_camera.half_height*_camera.zoom;
    const Point corners[]={{-dx,-dy},{s.width+dx,-dy},{-dx,s.height+dy},{s.width+dx,s.height+dy}};
    double xmin=512,ymin=512,xmax=0,ymax=0;
    for (Point p:corners) {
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
    const auto state=_unit->state();
    const auto p=_camera.project(double(state.fixed.x)/UnitMotion::ticks_per_tile+.5,
                                 double(state.fixed.y)/UnitMotion::ticks_per_tile+.5);
    if (!p) return;
    const double r=7*std::sqrt(_camera.zoom);
    CGContextSetRGBFillColor(context,0,0,0,.55);
    CGContextFillEllipseInRect(context,CGRectMake(p->x-r*1.2,p->y-r*.45,r*2.4,r*.9));
    CGContextSetRGBFillColor(context,.96,.69,.31,1);
    CGContextFillEllipseInRect(context,CGRectMake(p->x-r,p->y-r*2,r*2,r*2));
}
@end

@interface DEMovement : UIViewController <UIDocumentPickerDelegate>
@end

@implementation DEMovement {
    DEBoard *_board;
    UILabel *_status;
    CADisplayLink *_clock;
    CFTimeInterval _last,_carry;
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
    _status.text=@"Bản đồ mẫu · Chạm để đi";
    _status.accessibilityIdentifier=@"movement-status";
    __weak UILabel *status=_status;
    _board.report=^(NSString *message) { status.text=message; };

    UIButton *open=[UIButton buttonWithType:UIButtonTypeSystem];
    [open setTitle:@"Mở D2G" forState:UIControlStateNormal];
    [open addTarget:self action:@selector(openMap) forControlEvents:UIControlEventTouchUpInside];
    UIButton *stop=[UIButton buttonWithType:UIButtonTypeSystem];
    [stop setTitle:@"Dừng" forState:UIControlStateNormal];
    [stop addTarget:self action:@selector(stopUnit) forControlEvents:UIControlEventTouchUpInside];
    UIStackView *bar=[[UIStackView alloc] initWithArrangedSubviews:@[open,stop,_status]];
    bar.spacing=16;
    bar.alignment=UIStackViewAlignmentCenter;
    bar.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:bar];
    auto *safe=self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [bar.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:16],
        [bar.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-16],
        [bar.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [open.heightAnchor constraintGreaterThanOrEqualToConstant:44],
        [stop.heightAnchor constraintGreaterThanOrEqualToConstant:44],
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
        _last=0; _carry=0;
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
    if (_last>0) {
        _carry+=std::clamp(link.timestamp-_last,0.,.1)*48;
        const auto ticks=static_cast<unsigned>(_carry);
        _carry-=ticks;
        [_board advance:ticks];
    }
    _last=link.timestamp;
}

- (void)stopUnit { [_board halt]; }

- (void)openMap {
    UIDocumentPickerViewController *picker=[[UIDocumentPickerViewController alloc]
        initForOpeningContentTypes:@[UTTypeData] asCopy:YES];
    picker.delegate=self;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    (void)controller;
    NSURL *url=urls.firstObject;
    if (!url) return;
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
    _status.text=@"Đã mở bản đồ · Chạm để đi";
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
