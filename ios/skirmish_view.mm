#import "skirmish_view.h"
#import <QuartzCore/QuartzCore.h>
#include "skirmish_trial.hpp"
#include "active_frame_clock.hpp"

using namespace deche2;
namespace {
struct LayoutGrid {
    CGFloat side=0,x=0,y=0;
    CGRect box(double i,double j)const{return CGRectMake(x+side*i,y+side*j,side,side);}
};
LayoutGrid fitGrid(CGSize bounds,const TerrainGrid &g) {
    const CGFloat s=std::max(CGFloat(0),std::min((bounds.width-16)/g.width,(bounds.height-16)/g.height));
    return {s,(bounds.width-g.width*s)/2,(bounds.height-g.height*s)/2};
}
}

@interface DESkirmishBoard : UIView
@property(nonatomic,assign) const SkirmishTrial *match;
@property(nonatomic,assign) NSInteger selectedUnit;
@property(nonatomic,copy) void (^onTileTap)(int,int);
@end

@implementation DESkirmishBoard
- (instancetype)initWithFrame:(CGRect)r {
    if((self=[super initWithFrame:r])) {
        self.backgroundColor=[UIColor colorWithRed:.06 green:.09 blue:.11 alpha:1];
        self.contentMode=UIViewContentModeRedraw;
        _selectedUnit=-1;
        [self addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tapped:)]];
    }
    return self;
}
- (void)tapped:(UITapGestureRecognizer *)gesture {
    if(!_match || !_onTileTap)return;
    const auto &g=_match->economy().terrain();
    const auto layout=fitGrid(self.bounds.size,g);
    if(layout.side<=0)return;
    const auto p=[gesture locationInView:self];
    const int x=int(std::floor((p.x-layout.x)/layout.side)),y=int(std::floor((p.y-layout.y)/layout.side));
    if(x>=0 && y>=0 && unsigned(x)<g.width && unsigned(y)<g.height)_onTileTap(x,y);
}
- (void)drawRect:(CGRect)dirty {
    (void)dirty;if(!_match)return;
    CGContextRef context=UIGraphicsGetCurrentContext();if(!context)return;
    const auto &eco=_match->economy();const auto &g=eco.terrain();const auto l=fitGrid(self.bounds.size,g);
    if(l.side<2)return;
    for(unsigned y=0;y<g.height;++y)for(unsigned x=0;x<g.width;++x){
        if(g.mask[std::size_t(y)*g.width+x])CGContextSetRGBFillColor(context,.19,.27,.25,1);
        else CGContextSetRGBFillColor(context,.12,.20,.32,1);
        CGContextFillRect(context,CGRectInset(l.box(x,y),.5,.5));
    }
    auto town=eco.town();auto bush=eco.bush();
    CGContextSetRGBFillColor(context,.61,.49,.31,1);
    CGContextFillRect(context,CGRectInset(l.box(town.x,town.y),l.side*.15,l.side*.15));
    CGContextSetRGBFillColor(context,.45,.68,.31,1);
    if(eco.state().bush_left)CGContextFillEllipseInRect(context,CGRectInset(l.box(bush.x,bush.y),l.side*.14,l.side*.14));
    auto actorBox=[&](UnitState s) {return l.box(double(s.fixed.x)/UnitMotion::ticks_per_tile,
                                               double(s.fixed.y)/UnitMotion::ticks_per_tile);};
    CGContextSetRGBFillColor(context,.92,.80,.43,1);
    CGContextFillEllipseInRect(context,CGRectInset(actorBox(eco.worker()),l.side*.25,l.side*.25));
    const auto &actors=_match->fighters();
    for(std::size_t i=0;i<actors.size();++i) {
        const auto &u=actors[i];if(!u.hp)continue;
        CGRect sq=actorBox(u.motion.state());
        const bool ours=u.side==TrialSide::player;
        if(ours)CGContextSetRGBFillColor(context,.33,.72,.97,1); else CGContextSetRGBFillColor(context,.94,.36,.29,1);
        CGContextFillEllipseInRect(context,CGRectInset(sq,l.side*.20,l.side*.20));
        if(NSInteger(i)==_selectedUnit) {
            CGContextSetRGBStrokeColor(context,1,1,1,1);CGContextSetLineWidth(context,1.3);
            CGContextStrokeEllipseInRect(context,CGRectInset(sq,l.side*.10,l.side*.10));
        }
        const auto hp=CGFloat(u.hp)/u.max_hp;
        CGContextSetRGBFillColor(context,.01,.04,.08,1);
        const CGRect bar=CGRectMake(sq.origin.x+l.side*.12,sq.origin.y+l.side*.05,l.side*.76,3);
        CGContextFillRect(context,bar);
        CGContextSetRGBFillColor(context,.52,.89,.33,1);
        CGContextFillRect(context,CGRectMake(bar.origin.x,bar.origin.y,bar.size.width*hp,bar.size.height));
    }
}
@end

@implementation DESkirmish {
    std::optional<SkirmishTrial> _match;
    DESkirmishBoard *_gridView;
    CADisplayLink *_link;
    ActiveFrameClock _frameClock;
    UILabel *_overview,*_hint;
    std::size_t _selected;
}
- (UIButton *)button:(NSString *)title action:(SEL)selector {
    UIButton *b=[UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b addTarget:self action:selector forControlEvents:UIControlEventTouchUpInside];
    [b.heightAnchor constraintGreaterThanOrEqualToConstant:44].active=YES;
    return b;
}
- (UILabel *)label:(UIFontTextStyle)style {
    UILabel *l=[UILabel new];l.textColor=UIColor.whiteColor;l.numberOfLines=0;
    l.font=[UIFont preferredFontForTextStyle:style];l.adjustsFontForContentSizeCategory=YES;
    return l;
}
- (void)viewDidLoad {
    [super viewDidLoad];self.view.backgroundColor=[UIColor colorWithRed:.06 green:.09 blue:.11 alpha:1];
    _overview=[self label:UIFontTextStyleBody];_overview.accessibilityIdentifier=@"skirmish-overview";
    _hint=[self label:UIFontTextStyleFootnote];_hint.textColor=UIColor.lightGrayColor;
    UIButton *exit=[self button:@"Về bản đồ" action:@selector(closeMatch)];
    UIButton *reset=[self button:@"Chơi lại" action:@selector(resetMatch)];
    UIButton *g=[self button:@"Thu lương" action:@selector(gather)];
    UIButton *t=[self button:@"Tạo quân" action:@selector(train)];
    UIButton *a=[self button:@"Đánh gần" action:@selector(attackNearest)];
    UIStackView *actions=[[UIStackView alloc] initWithArrangedSubviews:@[g,t,a]];
    actions.distribution=UIStackViewDistributionFillEqually;
    UIStackView *nav=[[UIStackView alloc] initWithArrangedSubviews:@[exit,reset]];
    nav.distribution=UIStackViewDistributionFillEqually;
    UILabel *name=[self label:UIFontTextStyleTitle2];name.text=@"Trận thử ngoại tuyến";
    UIStackView *bar=[[UIStackView alloc]initWithArrangedSubviews:@[nav,name,_overview,actions,_hint]];
    bar.spacing=4;bar.axis=UILayoutConstraintAxisVertical;bar.translatesAutoresizingMaskIntoConstraints=NO;
    _gridView=[[DESkirmishBoard alloc] initWithFrame:CGRectZero];
    _gridView.translatesAutoresizingMaskIntoConstraints=NO;
    __weak DESkirmish *weakSelf=self;
    _gridView.onTileTap=^(int x,int y){[weakSelf orderTileX:x y:y];};
    [self.view addSubview:bar];[self.view addSubview:_gridView];
    auto *safe=self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [bar.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [bar.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:16],
        [bar.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-16],
        [_gridView.topAnchor constraintEqualToAnchor:bar.bottomAnchor constant:4],
        [_gridView.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [_gridView.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [_gridView.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor]
    ]];
    [self resetMatch];
}
- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];_frameClock.reset();
    if(!_link){_link=[CADisplayLink displayLinkWithTarget:self selector:@selector(step:)];
        [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];}
}
- (void)viewWillDisappear:(BOOL)animated {
    [_link invalidate];_link=nil;_frameClock.reset();[super viewWillDisappear:animated];
}
- (void)resetMatch {
    _gridView.match=nullptr;_match=SkirmishTrial::demo();_gridView.match=&*_match;
    _selected=0;_frameClock.reset();
    _hint.text=@"Chạm quân xanh để chọn, đất để đi, quân đỏ để đánh. Bản đồ và chỉ số giả lập.";
    [self refresh];
}
- (void)closeMatch { [self dismissViewControllerAnimated:YES completion:nil]; }
- (void)gather {
    if(_match->gather())_hint.text=@"Đã cho dân đi thu lương.";
    else if(_match->result()==TrialResult::playing)_hint.text=@"Dân đang làm việc hoặc kho quả đã hết.";
    [self refresh];
}
- (void)train {
    switch(_match->train()){
        case SkirmishTrial::Train::accepted:_hint.text=@"Đã trừ 50 lương và xếp hàng một quân.";break;
        case SkirmishTrial::Train::insufficient:_hint.text=@"Chưa đủ 50 lương.";break;
        case SkirmishTrial::Train::busy:_hint.text=@"Đã có quân trong hàng chờ.";break;
        case SkirmishTrial::Train::at_limit:_hint.text=@"Đã đạt giới hạn của trận thử.";break;
        case SkirmishTrial::Train::ended:break;
    }
    [self refresh];
}
- (void)selectLive {
    const auto &u=_match->fighters();
    if(_selected<u.size()&&u[_selected].hp&&u[_selected].side==TrialSide::player)return;
    _selected=u.size();
    for(std::size_t i=0;i<u.size();++i)if(u[i].hp&&u[i].side==TrialSide::player){_selected=i;break;}
}
- (void)attackNearest {
    if(_match->result()!=TrialResult::playing)return;
    [self selectLive];const auto &u=_match->fighters();
    if(_selected>=u.size())return;
    const auto from=u[_selected].motion.state().last_tile;
    auto dist=std::numeric_limits<int>::max();std::optional<std::size_t> best;
    for(std::size_t i=0;i<u.size();++i)if(u[i].hp&&u[i].side==TrialSide::rival){
        const auto t=u[i].motion.state().last_tile;
        const auto d=std::abs(t.x-from.x)+std::abs(t.y-from.y);
        if(d<dist){dist=d;best=i;}
    }
    if(best)_hint.text=_match->attack(_selected,*best)?@"Đã ra lệnh tấn công.":@"Không đến được quân địch.";
    [self refresh];
}
- (void)orderTileX:(int)x y:(int)y {
    if(_match->result()!=TrialResult::playing)return;
    [self selectLive];const auto &u=_match->fighters();
    std::optional<std::size_t> foe;
    for(std::size_t i=0;i<u.size();++i)if(u[i].hp){
        const auto p=u[i].motion.state().fixed;
        if(p.x/UnitMotion::ticks_per_tile!=x || p.y/UnitMotion::ticks_per_tile!=y)continue;
        if(u[i].side==TrialSide::player){_selected=i;_hint.text=@"Đã chọn quân.";[self refresh];return;}
        foe=i;
    }
    const bool ok=foe?_match->attack(_selected,*foe):_match->move(_selected,{x,y});
    _hint.text=ok?(foe?@"Đã ra lệnh tấn công.":@"Đã ra lệnh di chuyển."):@"Không nhận lệnh ở ô này.";
    [self refresh];
}
- (void)step:(CADisplayLink *)link {
    if(!_match)return;
    const bool active=_match->result()==TrialResult::playing && UIApplication.sharedApplication.applicationState==UIApplicationStateActive;
    const auto frame=_frameClock.sample(link.timestamp,active);
    if(frame.ticks){_match->tick(frame.ticks);[self refresh];}
}
- (void)refresh {
    if(!_match)return;
    [self selectLive];
    _gridView.selectedUnit=_selected<_match->fighters().size()?NSInteger(_selected):-1;
    NSString *result=@"Đang chơi";
    switch(_match->result()){
        case TrialResult::playing:break;
        case TrialResult::victory:result=@"Thắng"; break;
        case TrialResult::defeat:result=@"Thua"; break;
        case TrialResult::draw:result=@"Hòa"; break;
    }
    NSString *train=_match->blocked_spawn()?@" · Chờ chỗ trống":_match->training()?@" · Đang tạo quân":@"";
    const auto s=_match->economy().state();
    NSString *next=[NSString stringWithFormat:@"%@ · Lương %u · Quân %u/%u%@",
       result,s.food,_match->living(TrialSide::player),_match->living(TrialSide::rival),train];
    if(![next isEqualToString:_overview.text])_overview.text=next;
    [_gridView setNeedsDisplay];
}
@end
