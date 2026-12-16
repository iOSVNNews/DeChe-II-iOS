#import "economy_view.h"
#import <QuartzCore/QuartzCore.h>
#include "economy_trial.hpp"
#include "active_frame_clock.hpp"

using deche2::EconomyTrial;
using deche2::Tile;

@interface DEEconomyBoard : UIView
@property(nonatomic,assign) const EconomyTrial *model;
@end

@implementation DEEconomyBoard
- (void)drawRect:(CGRect)unused {
    (void)unused;
    const auto *m=self.model;
    if(!m) return;
    CGContextRef ctx=UIGraphicsGetCurrentContext();
    if(!ctx) return;
    const auto &g=m->terrain();
    const CGFloat side=std::max(CGFloat(0),std::min((self.bounds.size.width-12)/g.width,(self.bounds.size.height-12)/g.height));
    if(side<2) return;
    const auto ox=(self.bounds.size.width-g.width*side)/2, oy=(self.bounds.size.height-g.height*side)/2;
    const auto tileRect=[&](double x,double y){return CGRectMake(ox+x*side,oy+y*side,side,side);};
    for(unsigned y=0;y<g.height;++y) for(unsigned x=0;x<g.width;++x) {
        if(g.mask[std::size_t(y)*g.width+x]) CGContextSetRGBFillColor(ctx,.19,.27,.25,1);
        else CGContextSetRGBFillColor(ctx,.13,.22,.31,1);
        CGContextFillRect(ctx,CGRectInset(tileRect(x,y),.5,.5));
    }
    const auto town=m->town(),bush=m->bush();
    CGContextSetRGBFillColor(ctx,.69,.54,.28,1);
    CGContextFillRect(ctx,CGRectInset(tileRect(town.x,town.y),side*.14,side*.14));
    CGContextSetRGBFillColor(ctx,.44,.61,.30,1);
    if(m->state().bush_left)CGContextFillEllipseInRect(ctx,CGRectInset(tileRect(bush.x,bush.y),side*.15,side*.15));
    const auto drawUnit=[&](deche2::UnitState u, bool worker) {
        const auto px=double(u.fixed.x)/deche2::UnitMotion::ticks_per_tile;
        const auto py=double(u.fixed.y)/deche2::UnitMotion::ticks_per_tile;
        CGContextSetRGBFillColor(ctx,worker ?.89:.40,worker ?.82:.75,worker ?.55:.92,1);
        CGContextFillEllipseInRect(ctx,CGRectInset(tileRect(px,py),side*.23,side*.23));
    };
    drawUnit(m->worker(),true);
    for(const auto &recruit:m->recruits())drawUnit(recruit.state(),false);
}
@end

@implementation DEEconomy {
    std::optional<EconomyTrial> _trial;
    DEEconomyBoard *_economyBoard;
    UILabel *_stateLabel;
    UILabel *_messageLabel;
    CADisplayLink *_link;
    deche2::ActiveFrameClock _clock;
}

- (UIButton *)action:(NSString *)name selector:(SEL)selector {
    UIButton *b=[UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:name forState:UIControlStateNormal];
    [b addTarget:self action:selector forControlEvents:UIControlEventTouchUpInside];
    [b.heightAnchor constraintGreaterThanOrEqualToConstant:44].active=YES;
    return b;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor=[UIColor colorWithRed:.06 green:.09 blue:.11 alpha:1];
    _trial=EconomyTrial::demo();
    UILabel *title=[UILabel new];title.text=@"Thử kinh tế ngoại tuyến";
    title.textColor=UIColor.whiteColor;title.font=[UIFont preferredFontForTextStyle:UIFontTextStyleTitle2];
    title.adjustsFontForContentSizeCategory=YES;
    UILabel *note=[UILabel new];note.text=@"Bản đồ và chỉ số thử nghiệm. Không cần import data.";
    note.font=[UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
    note.textColor=UIColor.lightGrayColor;note.numberOfLines=0;note.adjustsFontForContentSizeCategory=YES;
    _stateLabel=[UILabel new];_stateLabel.textColor=UIColor.whiteColor;_stateLabel.numberOfLines=0;
    _stateLabel.font=[UIFont preferredFontForTextStyle:UIFontTextStyleBody];_stateLabel.adjustsFontForContentSizeCategory=YES;
    _stateLabel.accessibilityIdentifier=@"economy-state";
    _messageLabel=[UILabel new];_messageLabel.textColor=UIColor.lightGrayColor;_messageLabel.numberOfLines=0;
    _messageLabel.font=[UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];_messageLabel.adjustsFontForContentSizeCategory=YES;
    _messageLabel.text=@"Chạm Thu lương để bắt đầu.";
    UIButton *back=[self action:@"Về bản đồ" selector:@selector(done)];
    UIButton *gather=[self action:@"Thu lương" selector:@selector(gather)];
    UIButton *train=[self action:@"Tạo dân (50)" selector:@selector(train)];
    UIButton *stop=[self action:@"Dừng thu" selector:@selector(stopWork)];
    gather.accessibilityIdentifier=@"economy-gather";train.accessibilityIdentifier=@"economy-train";
    UIStackView *orders=[[UIStackView alloc] initWithArrangedSubviews:@[gather,train,stop]];
    orders.distribution=UIStackViewDistributionFillEqually;
    UIStackView *stack=[[UIStackView alloc] initWithArrangedSubviews:@[back,title,note,orders,_stateLabel,_messageLabel]];
    stack.axis=UILayoutConstraintAxisVertical;stack.spacing=5;
    stack.translatesAutoresizingMaskIntoConstraints=NO;[self.view addSubview:stack];
    _economyBoard=[DEEconomyBoard new];
    _economyBoard.translatesAutoresizingMaskIntoConstraints=NO;
    _economyBoard.model=&*_trial;
    [self.view addSubview:_economyBoard];
    auto *safe=self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
      [stack.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:16],
      [stack.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-16],
      [stack.topAnchor constraintEqualToAnchor:safe.topAnchor],
      [_economyBoard.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
      [_economyBoard.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
      [_economyBoard.topAnchor constraintEqualToAnchor:stack.bottomAnchor constant:8],
      [_economyBoard.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor]
    ]];
    [self updateDisplay];
}

- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    _clock.reset();
    if(!_link){_link=[CADisplayLink displayLinkWithTarget:self selector:@selector(frame:)];[_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];}
}
- (void)viewWillDisappear:(BOOL)animated {
    [_link invalidate];_link=nil;_clock.reset();
    [super viewWillDisappear:animated];
}
- (void)done { [self dismissViewControllerAnimated:YES completion:nil]; }
- (void)gather {
    switch(_trial->order_gather()){
        case EconomyTrial::Order::accepted:_messageLabel.text=@"Đã nhận lệnh thu lương.";break;
        case EconomyTrial::Order::no_food:_messageLabel.text=@"Bụi quả hết lương.";break;
        case EconomyTrial::Order::no_route:_messageLabel.text=@"Không tìm được đường.";break;
        case EconomyTrial::Order::already_working:_messageLabel.text=@"Dân đang thu hoặc về nộp.";break;
    }
    [self updateDisplay];
}
- (void)train {
    switch(_trial->order_train()){
        case EconomyTrial::Train::accepted:_messageLabel.text=@"Đã trừ 50 lương và bắt đầu tạo dân.";break;
        case EconomyTrial::Train::insufficient_food:_messageLabel.text=@"Chưa đủ 50 lương.";break;
        case EconomyTrial::Train::already_queued:_messageLabel.text=@"Đã có một dân trong hàng chờ.";break;
        case EconomyTrial::Train::at_limit:_messageLabel.text=@"Đã đạt giới hạn dân của bản thử.";break;
    }
    [self updateDisplay];
}
- (void)stopWork {
    _trial->stop_work();
    _messageLabel.text=@"Đã dừng thu lương. Lương đang mang không bị mất.";
    [self updateDisplay];
}
- (void)frame:(CADisplayLink *)link {
    const bool active=_trial && _trial->active() && UIApplication.sharedApplication.applicationState==UIApplicationStateActive;
    const auto frame=_clock.sample(link.timestamp,active);
    if(frame.ticks){_trial->tick(frame.ticks);[self updateDisplay];}
}
- (void)updateDisplay {
    if(!_trial)return;
    const auto v=_trial->state();
    NSString *phase=@"Đang đứng";
    switch(v.work) {
        case EconomyTrial::Work::idle:break;
        case EconomyTrial::Work::to_food:phase=@"Đang tới bụi quả";break;
        case EconomyTrial::Work::gathering:phase=@"Đang hái quả";break;
        case EconomyTrial::Work::to_store:phase=@"Đang về nộp lương";break;
        case EconomyTrial::Work::blocked:phase=@"Không có đường";break;
    }
    NSString *train=v.spawn_blocked ? @" · Lối ra đang bị chặn" : v.training ? @" · Đang tạo dân" : @"";
    NSString *next=[NSString stringWithFormat:@"Lương: %u   Mang: %u   Bụi quả: %u   Dân: %u\n%@%@",
                    v.food,v.carried,v.bush_left,v.villagers,phase,train];
    if(![next isEqualToString:_stateLabel.text])_stateLabel.text=next;
    [_economyBoard setNeedsDisplay];
}
@end
