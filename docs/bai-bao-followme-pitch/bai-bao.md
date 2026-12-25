# Bám mục tiêu hai trục bằng yaw và pitch cho quadrotor có camera gắn cứng: bù trễ ảnh, phân tích ổn định và đánh giá mô phỏng trên firmware LibrePilot

**[Tên tác giả]**

*[Đơn vị công tác, địa chỉ thư điện tử]*

## Tóm tắt

Bài báo trình bày chế độ điều khiển FollowMe‑Pitch, trong đó một quadrotor có camera gắn cứng giữ vật ở giữa ảnh theo cả hai chiều: xoay yaw để đưa vật về giữa theo trục X và nghiêng pitch để đưa vật về giữa theo trục Y. Vị trí vật do một máy tính nhúng xử lý ảnh gửi tới bộ điều khiển bay ở khoảng 8 Hz với độ trễ hàng trăm mili giây. Mỗi phép đo được đổi thành phương vị và góc ngẩng của vật trong hệ ngang bằng tư thế của quadrotor *tại thời điểm chụp ảnh*, sau đó được lọc và dự đoán bằng bộ lọc α–β, rồi đưa vào hai luật PD riêng cho yaw và pitch. Chúng tôi chỉ ra rằng khi trường nhìn (FOV) và độ trễ được khai báo đúng, chuyển động của chính quadrotor bị loại khỏi phép đo; nhờ đó trễ ảnh không ảnh hưởng tới ổn định và hai kênh tách rời nhau ở mức phép đo. Khi khai báo sai, mỗi kênh có một vòng phản hồi dư với biên ổn định tính được. Đánh giá được thực hiện bằng mô phỏng biên dịch trực tiếp mã nguồn firmware, và mô hình giải tích khớp mô phỏng trong 0,5% về biên độ và 0,27° về pha ở cả hai kênh. Với bước nhảy đồng thời 15° ngang và 10° dọc, trễ 0,35 s, bù trễ giảm vọt lố từ 1,45° (yaw) và 1,20° (pitch) xuống 0. Với vật chạy theo elip ±15° × ±8° chu kỳ 8 s, sai số hướng tổng là 8,1° RMS; phần lớn do luật điều khiển và các vòng bên trong, không phải do trễ ảnh. Kết quả chưa được kiểm chứng trên phần cứng, và chế độ này chỉ phù hợp với khung thử giữ cố định tâm quadrotor.

**Từ khoá:** quadrotor, điều khiển theo thị giác, bám hai trục, bù trễ, bộ lọc α–β, ổn định vòng kín, LibrePilot.

## Abstract

This paper presents FollowMe‑Pitch, a control mode in which a quadrotor with a body‑fixed camera keeps an object centred along both image axes: it yaws to centre the object horizontally (X) and pitches to centre it vertically (Y). A companion computer reports the object at about 8 Hz with a latency of hundreds of milliseconds. Each measurement is converted to azimuth and elevation in the level frame using the attitude *at the time of image capture*, smoothed and extrapolated by an α–β filter, and fed to separate PD laws for yaw and pitch. We show that when field of view and latency are declared correctly, ego‑motion cancels from the measurement, so image latency does not affect stability and the two channels are decoupled at the measurement level. When they are not, each channel contains a residual feedback loop whose stability boundary can be computed. The evaluation compiles the actual firmware source into a simulation; the analytical model matches it within 0.5% in amplitude and 0.27° in phase on both channels. For a simultaneous step of 15° in azimuth and 10° in elevation with 0.35 s latency, compensation reduces overshoot from 1.45° (yaw) and 1.20° (pitch) to zero. For an object on a ±15° × ±8°, 8 s ellipse the total pointing error is 8.1° RMS, dominated by the control laws and inner loops rather than by latency. The results have not been validated on hardware, and the mode is only suitable for a test stand that holds the vehicle's centre in place.

**Keywords:** quadrotor, visual servoing, two‑axis tracking, latency compensation, α–β filter, closed‑loop stability, LibrePilot.

## 1. Giới thiệu

Quadrotor bám vật bằng camera thường dùng một máy tính nhúng để phát hiện và bám vật, còn bộ điều khiển bay giữ tư thế. Khi không có gimbal, chính thân quadrotor phải làm nhiệm vụ hướng camera: xoay yaw để bám theo chiều ngang và nghiêng pitch để bám theo chiều dọc. Cách này gọn nhẹ nhưng có ba khó khăn. Thứ nhất, camera gắn cứng nên mọi chuyển động của thân đều làm vật dịch chuyển trong ảnh. Thứ hai, ảnh tới bộ điều khiển bay sau một khoảng trễ đáng kể: mạng phát hiện vật thể kiểu YOLO [1] và bộ bám như CamShift [2] chạy trên máy nhúng cần hàng chục đến hàng trăm mili giây. Hai yếu tố này làm chuyển động của quadrotor trông giống chuyển động của vật, và dễ gây vọt lố hoặc dao động. Thứ ba, hai trục ảnh không độc lập: khi thân nghiêng, một chuyển động yaw làm vật dịch chuyển theo cả X lẫn Y.

Điều khiển theo thị giác có nền lý thuyết đầy đủ [3], và tính thiếu cơ cấu chấp hành của quadrotor đã được xử lý từ sớm trong khung điều khiển dựa trên ảnh [4]. Một hướng phổ biến là "camera ảo": chiếu lại đặc trưng ảnh lên một mặt phẳng không nghiêng theo thân, nhờ đó tách góc roll và pitch khỏi sai số ảnh [5]. Bám vật thể tổng quát không cần GPS đã được trình diễn trên quadrotor thương mại [6]. Ảnh hưởng của trễ nhận thức tới tốc độ bay an toàn được phân tích trong [7]. Với vòng có trễ biết trước, bộ dự báo Smith [8] đưa trễ ra ngoài vòng kín bằng mô hình đối tượng.

Bài báo này xét một bài toán hẹp: dùng đồng thời yaw và pitch để giữ vật ở giữa ảnh, trên một bộ điều khiển bay nhúng, với phép đo thưa và trễ. Đây là bước đầu trong quá trình phát triển chế độ bám vật của dự án, được dùng trên khung thử cho phép quadrotor xoay yaw và nghiêng pitch nhưng khoá roll và không cho tịnh tiến. Đóng góp gồm:

1. Một thiết kế gọn, chạy trên vi điều khiển, dùng chung một bộ đổi hướng theo tư thế lúc chụp và một bộ lọc α–β cho cả hai trục, với hai luật PD phù hợp với hai kiểu chấp hành khác nhau: lệnh *tốc độ* yaw và lệnh *góc* pitch (mục 3).
2. Phân tích cho thấy khi tham số khai báo đúng, vòng phản hồi thị giác triệt tiêu ở cả hai kênh và hai kênh tách rời ở mức phép đo; khi FOV hoặc độ trễ khai báo sai, biên ổn định của từng kênh tính được (mục 4).
3. Đánh giá tái lập được, chạy trên chính mã nguồn firmware với hai kênh hoạt động đồng thời, gồm cả những kết quả bất lợi: bù trễ không giúp bám vật chuyển động tốt hơn, và chế độ này không dùng được khi bay tự do (mục 5 và 6).

Từng thành phần (bù nghiêng, lọc α–β, bù trễ) đều đã có trong tài liệu; đóng góp nằm ở cách kết hợp, phân tích và đánh giá.

## 2. Mô tả bài toán

### 2.1 Hệ thống

Hệ thống (Hình 1) gồm camera OV5647 ở 640×480, máy tính Raspberry Pi 4B phát hiện và bám một quả bóng, và bộ điều khiển bay STM32F405 chạy LibrePilot. Với mỗi ảnh, máy tính nhúng gửi qua UART toạ độ tâm vật $(x,y)\in[-1,\,1]^2$ so với tâm ảnh ($x$ dương sang phải, $y$ dương xuống dưới), độ tin cậy và tuổi ảnh $a$ tính tới lúc gửi. Trên thiết bị, tần số gửi đo được khi đang bám là khoảng 8 Hz. Bộ điều khiển FollowMe chạy ở 50 Hz và chỉ sinh điểm đặt; các vòng tư thế và tốc độ góc có sẵn của firmware thực hiện điểm đặt đó.

![Hình 1. Cấu trúc điều khiển. Khối trong khung nét đứt nằm trong firmware FollowMe. A, E là phương vị và góc ngẩng của vật, a là tuổi ảnh, rc là lệnh tốc độ yaw, θc là điểm đặt pitch. Khối lịch sử tư thế lấy lại tư thế tại lúc chụp.](hinh/h1-so-do.svg "wide")

Bảng 1 tóm tắt hai kênh. Roll luôn được đặt bằng 0. Ga lấy trực tiếp từ cần điều khiển của phi công, vì trên khung thử không có chuyển động lên xuống để vòng giữ độ cao phản hồi.

**Bảng 1. Hai kênh điều khiển.**

| | Kênh X | Kênh Y |
|---|---|---|
| Sai lệch trong ảnh | ngang, $x$ | dọc, $y$ |
| Góc của vật | phương vị $A$ | góc ngẩng $E$ |
| Trục chấp hành | yaw $\psi$ | pitch $\theta$ |
| Lệnh gửi xuống | tốc độ góc $r_c$ | góc $\theta_c$ |
| Vòng bên trong | tốc độ yaw | góc rồi tốc độ pitch |
| Khoảng bám | không giới hạn góc | $\lvert E-c\rvert\le\theta_{\max}$ |

### 2.2 Quan hệ hình học

Gọi góc lệch của vật so với trục camera (Hình 2) là:

$$\eta=A-\psi,\qquad \varepsilon=E-\theta-c \tag{1}$$

Khi vật ở gần tâm ảnh và roll bằng 0:

$$x\approx\frac{\eta\cos E}{\tan(\Phi_h/2)},\qquad y\approx-\frac{\varepsilon}{\tan(\Phi_v/2)} \tag{2}$$

![Hình 2. Các góc dùng trong bài: ψ, θ là yaw và pitch của thân, c là góc gắn camera, A và E là phương vị và góc ngẩng của vật, η và ε là góc lệch của vật so với trục camera.](hinh/h2-hinh-hoc.svg)

với $\Phi_h,\Phi_v$ là FOV ngang và dọc. Mục tiêu điều khiển là $\eta\to0$ và $\varepsilon\to 0$ đồng thời, tức là $\psi\to A$ và $\theta\to E-c$. Trên khung thử, tâm quadrotor đứng yên nên $A$ và $E$ không phụ thuộc $\psi$ và $\theta$. Khi bay tự do điều này không còn đúng (mục 5.7).

## 3. Thiết kế bộ điều khiển

### 3.1 Từ điểm ảnh ra hướng trong hệ ngang

Tia nhìn trong hệ camera là:

$$\mathbf r_c=\big[1,\;\;x\tan(\Phi_h/2),\;\;y\tan(\Phi_v/2)\big]^\top$$

Tia này được xoay về hệ ngang có cùng hướng mũi với quadrotor:

$$\mathbf r=\mathbf R_y(\theta)\,\mathbf R_x(\phi)\,\mathbf R_y(c)\,\mathbf r_c \tag{3}$$

$$\begin{aligned}A^m&=\psi+\operatorname{atan2}(r_2,\,r_1)\\ E^m&=\operatorname{atan2}\!\Big(-r_3,\sqrt{r_1^2+r_2^2}\Big)\end{aligned} \tag{4}$$

với $\phi,\theta,\psi$ là roll, pitch, yaw. Phép xoay đầy đủ là điều kiện để hai kênh chạy cùng lúc: nếu chỉ lấy arctan của từng trục ảnh rồi cộng góc tư thế, khi thân nghiêng và vật ở gần mép ảnh, sai lệch của trục này lọt sang trục kia (mục 5.2).

### 3.2 Bù trễ bằng lịch sử tư thế

Các góc trong (3) và (4) phải là tư thế tại lúc chụp. Bộ điều khiển lưu 64 mẫu tư thế cách nhau ít nhất 19 ms, tức hơn 1,2 s, và nội suy tuyến tính tại thời điểm $t-a$. Tuổi $a$ do máy tính nhúng gửi kèm; nếu không có thì dùng một hằng số cấu hình. Khác với bộ dự báo Smith, cách này không cần mô hình động học của quadrotor, vì tư thế quá khứ đã được đo trực tiếp.

### 3.3 Ước lượng và dự đoán hướng của vật

Hai góc đo dùng chung một bộ lọc. Ký hiệu $z$ là $A$ hoặc $E$, $T$ là khoảng cách giữa hai lần chụp và $p=e^{-T/T_f}$. Bộ lọc α–β [9] cập nhật góc $\hat z_k$ và tốc độ $\hat\omega_k$:

$$\begin{aligned} e_k&=z_k^{m}-(\hat z_{k-1}+\hat\omega_{k-1}T)\\ \hat z_k&=\hat z_{k-1}+\hat\omega_{k-1}T+(1-p^2)\,e_k\\ \hat\omega_k&=\hat\omega_{k-1}+\tfrac{(1-p)^2}{T}\,e_k \end{aligned} \tag{5}$$

Cách chọn này đặt cả hai cực tại $p$ (tắt dần tới hạn), nên chỉ còn một tham số chỉnh là $T_f$, và tự thích ứng khi $T$ thay đổi. Giữa hai ảnh, góc hiện tại được ngoại suy:

$$\hat z(t)=\hat z_k+\hat\omega_k\,\min(t-t_k,\;0{,}5\text{ s}) \tag{6}$$

trong đó $t_k$ là thời điểm chụp. Bộ lọc khởi động lại cho cả hai trục khi mất vật quá 300 ms, khi định danh vật thay đổi, hoặc khi góc đo của một trong hai trục lệch hơn 20° so với dự đoán. Các phép trừ phương vị đều được đưa về khoảng ±180°.

### 3.4 Kênh X: luật yaw

Lệnh là tốc độ góc yaw, với $\psi$ lấy ở thời điểm *hiện tại*:

$$r_c=\operatorname{sat}\!\big(K_p^{\psi}(\hat A-\psi)+K_d^{\psi}\,\hat\omega_A,\;r_{\max}\big) \tag{7}$$

Số hạng $K_d^{\psi}\hat\omega_A$ là tiếp thẳng theo tốc độ của *vật*, không phải đạo hàm của sai số, nên nó không khuếch đại chuyển động của chính quadrotor. Khi mất vật, $r_c=0$ và quadrotor giữ nguyên hướng.

### 3.5 Kênh Y: luật pitch

Pitch được điều khiển bằng góc. Góc đích là $\theta^*=\operatorname{sat}(\hat E-c,\;\theta_{\max})$. Bộ điều khiển không đặt trực tiếp $\theta_c=\theta^*$ mà điều khiển tốc độ của điểm đặt:

$$u=\operatorname{sat}\!\big(K_p^{\theta}(\theta^*-\theta_c)+K_d^{\theta}\,\hat\omega_E,\;\dot\theta_{\max}\big) \tag{8}$$

$$\tau_r\ddot\theta_c+\dot\theta_c=u,\qquad |\theta_c|\le\theta_{\max} \tag{9}$$

Khâu trễ $\tau_r$ ngăn điểm đặt đổi vận tốc đột ngột mỗi khi có ảnh mới. Khi mất vật, $\hat\omega_E$ được đặt về 0 và điểm đặt được giữ nguyên ($\theta^*=\theta_c$) trong thời gian $T_h$, vì vật nhiều khả năng vẫn ở gần chỗ cũ. Hết thời gian này mà chưa thấy lại vật thì $\theta^*=0$ và thân trở về ngang theo cùng luật trên.

**Bảng 2. Tham số mặc định của bộ điều khiển và giả định của mô phỏng.**

| Ký hiệu | Ý nghĩa | Giá trị |
|---|---|---|
| $K_p^{\psi}$, $K_d^{\psi}$ | Hệ số kênh X | 1,0 s⁻¹; 0,2 |
| $r_{\max}$ | Giới hạn tốc độ yaw | 30 °/s |
| $K_p^{\theta}$, $K_d^{\theta}$ | Hệ số kênh Y | 1,0 s⁻¹; 0,5 |
| $\dot\theta_{\max}$, $\theta_{\max}$ | Giới hạn điểm đặt pitch | 15 °/s; 15° |
| $\tau_r$ | Khâu trễ tốc độ điểm đặt | 0,15 s |
| $T_h$ | Thời gian giữ pitch khi mất vật | 2 s |
| $T_f$ | Hằng số bộ lọc, chung hai kênh | 0,25 s |
| $\Phi_h$, $\Phi_v$ | FOV danh định | 54°; 41° |
| $K_\theta$, $K_\phi$ | Hệ số vòng tư thế (mặc định firmware) | 2,5 s⁻¹ |
| $\tau_\psi$, $\tau_q$ | Vòng tốc độ yaw, pitch (*giả định*) | 0,15 s; 0,08 s |
| $T$ | Chu kỳ ảnh (*theo 8 Hz đo được*) | 0,125 s ± 15% |
| $\tau$ | Độ trễ ảnh (*giả định*) | 0,2 và 0,35 s |

## 4. Phân tích

### 4.1 Hai kênh tách rời khi nào

Khi FOV, tuổi ảnh, góc gắn và tư thế đều đúng, (3)–(4) là nghịch đảo chính xác của phép chiếu, nên $A^m=A(t_k)$ và $E^m=E(t_k)$ với mọi góc, không cần giả thiết góc nhỏ. Mỗi kênh chỉ nhận chuyển động của vật theo trục của nó, dù thân đang xoay và nghiêng cùng lúc. Tương tác còn lại nằm ở động học thân, với $p_b,q,r$ là tốc độ góc trong hệ thân:

$$\begin{aligned}\dot\phi&=p_b+(q\sin\phi+r\cos\phi)\tan\theta\\ \dot\theta&=q\cos\phi-r\sin\phi\\ \dot\psi&=(q\sin\phi+r\cos\phi)/\cos\theta\end{aligned} \tag{10}$$

Nếu khung thử khoá roll ($\phi=0$) thì $\dot\theta=q$ và $\dot\psi=r/\cos\theta$: yaw không tác động tới pitch, còn pitch chỉ làm tăng độ lợi của kênh X không quá 3,5% khi $|\theta|\le15°$. Nếu roll tự do, xoay yaw khi thân đang nghiêng sinh ra roll, và roll lại làm lệch pitch. Ở trạng thái xác lập:

$$\phi\approx\frac{r\tan\theta}{K_\phi},\qquad \theta_c-\theta\approx\frac{r\sin\phi}{K_\theta} \tag{11}$$

Ngay ở giới hạn $r=30$ °/s và $\theta=15°$, (11) chỉ cho $\phi\approx3{,}2°$ và lệch pitch 0,7°. Vì vậy phần sau phân tích từng kênh riêng.

### 4.2 Vòng phản hồi dư

Xét góc nhỏ quanh tâm ảnh. Gọi $\chi$ là góc thân của một kênh ($\psi$ hoặc $\theta$) và $z$ là góc đích tương ứng ($A$ hoặc $E-c$). Gọi $\tau$ là tuổi thật của ảnh, $\hat\tau$ là tuổi khai báo, $\delta=\tau-\hat\tau$, và $g=\tan(\hat\Phi/2)/\tan(\Phi/2)$ là tỉ số giữa FOV khai báo và FOV thật của trục đó. Góc đo sau khi cộng tư thế là:

$$z^m=g\,[z(t_k)-\chi(t_k)]+\chi(t_k+\delta) \tag{12}$$

Phần phụ thuộc vào chính quadrotor còn lại là $\chi(t_k+\delta)-g\,\chi(t_k)$. Gọi $F(s)$ là hàm truyền từ góc đo tới góc thân. Hàm truyền kín của mỗi kênh là:

$$\frac{\chi}{z}=\frac{g\,F(s)}{1-L(s)},\qquad L(s)=F(s)\,\big(e^{s\delta}-g\big) \tag{13}$$

Hai kênh có cùng dạng (13) và chỉ khác ở $F$. Gọi $H_z,H_\omega$ là hàm truyền của bộ ước lượng tới $\hat z$ và $\hat\omega$. Bỏ qua giữ mẫu 50 Hz:

$$\begin{aligned}F_X&=\frac{K_p^{\psi}H_z+K_d^{\psi}H_\omega}{\tau_\psi s^2+s+K_p^{\psi}}\\[2pt] F_Y&=\frac{K_p^{\theta}H_z+K_d^{\theta}H_\omega}{\tau_r s^2+s+K_p^{\theta}}\cdot\frac{K_\theta}{\tau_q s^2+s+K_\theta}\end{aligned} \tag{14}$$

Kênh Y có thêm vòng tư thế nối tiếp, nên chậm hơn kênh X. Bù lại, khâu bậc hai của luật ở kênh Y dùng hằng số $\tau_r$ do ta chọn, còn ở kênh X nó dùng $\tau_\psi$ của thân. Hệ số tắt dần của khâu này là $1/(2\sqrt{K_p^{\psi}\tau_\psi})$, nên kênh X chỉ không tự vọt lố khi $K_p^{\psi}\tau_\psi\le1/4$.

Từ (13) rút ra ba tính chất cho cả hai kênh:

1. **Khi $g=1$, $\delta=0$ và tư thế đo đúng thì $L\equiv0$.** Không còn phản hồi thị giác quanh quadrotor; hệ là một chuỗi nối tiếp các khâu ổn định. Độ trễ $\tau$ chỉ làm chậm đáp ứng, không thể làm mất ổn định ở vùng tuyến tính.
2. **Sai số xác lập với vật đứng yên bằng 0 dù $g\neq1$.** Do $F(0)=1$ nên $\chi/z=g/(1-(1-g))=1$ tại $s=0$, miễn là hệ ổn định. FOV sai không làm lệch tâm, mà làm thay đổi động học.
3. **Góc gắn khai báo sai không ảnh hưởng trong mặt phẳng đứng.** Khi $g=1$, góc gắn khai báo được cộng vào ở (3) rồi trừ đi ở $\theta^*$, nên chỉ còn góc gắn thật. Tính chất này không còn chính xác khi vật lệch ngang, nên đây là một nguồn tương tác giữa hai kênh (mục 5.4).

### 4.3 Biên ổn định

Vì $F$ ổn định, mỗi kênh ổn định khi $1-L(j\omega)$ không quay quanh gốc toạ độ. Biên được tính bằng số, trong đó $F$ gồm cả hiệu ứng lấy mẫu ảnh theo chu kỳ $T$, giữ mẫu 50 Hz và ngoại suy (6).

**Bảng 3. Biên ổn định theo mô hình.** Hai dòng đầu: $g$ tới hạn khi $\delta=0$. Hai dòng sau: độ trễ tới hạn khi hoàn toàn không bù ($\hat\tau=0$).

| Điều kiện | Kênh X | Kênh Y |
|---|---|---|
| $g$ tới hạn, $\tau=0,2$ s | 3,34 | 2,60 |
| $g$ tới hạn, $\tau=0,35$ s | 2,58 | 2,26 |
| $\tau$ tới hạn không bù, $g=1$ | 1,02 s | 1,02 s |
| $\tau$ tới hạn không bù, $g=1,54$ | 0,60 s | 0,54 s |

Kênh Y có biên hẹp hơn trong ba trên bốn trường hợp của Bảng 3, nên nó quyết định sai số khai báo FOV cho phép.

### 4.4 Sai số bám vật chuyển động đều

Với vật có tốc độ góc không đổi $\omega$, và khi $L\equiv0$, bỏ qua giới hạn tốc độ và hiệu ứng rời rạc, sai số xác lập của hai kênh là:

$$\eta_\infty=\omega_A\,\frac{1-K_d^{\psi}}{K_p^{\psi}},\qquad \varepsilon_\infty=\omega_E\left(\frac{1-K_d^{\theta}}{K_p^{\theta}}+\frac{1}{K_\theta}\right) \tag{15}$$

Cả hai không chứa $\tau$, vì (6) ngoại suy đúng chuyển động đều. Kênh X có thể đạt sai số 0 với $K_d^{\psi}=1$, vì (7) khép vòng trên yaw thật. Kênh Y còn số hạng $1/K_\theta$ của vòng tư thế, vì (8) khép vòng trên điểm đặt chứ không trên pitch thật; việc chỉnh bộ điều khiển FollowMe với $K_d^{\theta}\le1$ không loại bỏ được nó.

## 5. Đánh giá bằng mô phỏng

### 5.1 Thiết lập

Tệp `followmehandler.c` của firmware được biên dịch nguyên bản cho máy tính và gọi mỗi 20 ms; giá trị mặc định lấy từ mã do công cụ sinh UAVObject của dự án tạo ra. Phần mô phỏng chỉ thay thế đồng hồ, kho dữ liệu, camera và động học quadrotor. Động học dùng đủ ba góc theo (10), tích phân ở bước 1 ms, với các vòng tốc độ góc xấp xỉ bậc nhất. Trừ khi nói khác, roll bị khoá như trên khung thử và **hai kênh luôn hoạt động đồng thời**.

Khi có nhiễu, tâm vật bị cộng nhiễu Gauss 1,5 điểm ảnh ở mỗi trục, độ trễ dao động với độ lệch chuẩn 20 ms, và kết quả là trung bình ± độ lệch chuẩn của 30 lần chạy (20 lần ở mục 5.6, 6 lần cho mỗi bộ tham số ở mục 5.5). Các mức nhiễu và trễ này là giả định. *Sai số tổng* là góc giữa trục camera và tia nhìn tới vật.

Bốn biến thể được tạo bằng cách tắt từng thành phần ở cả hai kênh qua tham số cấu hình: *không bù trễ* (coi ảnh là mới), *không lọc* ($T_f=0$, kéo theo $\hat\omega=0$), *không D* ($K_d=0$), và *P thuần* (tắt cả ba).

### 5.2 Kiểm tra mô hình

**Hình học.** Trên 19 901 tổ hợp ngẫu nhiên có vật trong khung hình (pitch ±15°, roll ±10°, góc gắn ±30°), hướng tính theo (3)–(4) lệch chưa tới 0,0001° so với một phép chiếu viết độc lập. Cách cộng góc theo từng trục lệch tới 15,9° ở phương vị (RMS 2,5°) và 5,7° ở góc ngẩng (RMS 1,5°).

**Động học.** Hình 3 so đáp ứng tần số của (13) với mô phỏng ở 11 chu kỳ từ 3 đến 40 s. Sai khác lớn nhất trên cả hai kênh là 0,5% về biên độ và 0,27° về pha. Với vật chạy ngang đều 5 °/s, (15) cho sai số kênh X là 5,0°, 4,0°, 2,5° và 0° ứng với $K_d^{\psi}$ = 0; 0,2; 0,5; 1, và mô phỏng cho 5,00°, 4,00°, 2,50° và 0,01°. Với vật đi lên đều 2 °/s, (15) cho kênh Y 2,80°, 1,80° và 0,80° ứng với $K_d^{\theta}$ = 0; 0,5; 1, còn mô phỏng cho 2,78°, 1,78° và 0,78°.

![Hình 3. Đáp ứng của góc thân theo chuyển động hình sin của vật khi hai kênh chạy cùng lúc (τ = 0,2 s). Đường: mô hình; dấu: mô phỏng. Trên đường chấm ở đồ thị dưới, bám cho sai số lớn hơn là đứng yên.](hinh/h3-tan-so.svg)

### 5.3 Bước nhảy hai trục và vai trò của từng thành phần

Trong thí nghiệm này, vật đứng yên ở 15° ngang và 10° dọc ngay từ đầu, và hai kênh cùng đưa nó về tâm ảnh. Bù trễ loại bỏ vọt lố ở cả hai kênh với mọi mức trễ đã thử, đúng với tính chất 1 (Bảng 4). Trong ảnh, vật đi gần như thẳng về tâm khi có bù trễ, còn khi không bù thì vòng quanh tâm trước khi dừng (Hình 4b). Đổi lại, khi trễ nhỏ, bản đầy đủ xác lập *chậm hơn* bản không bù. Hai biến thể không lọc và không D cho kết quả trùng với bản đầy đủ trong 0,01 s và không vọt lố, vì với vật đứng yên không nhiễu chúng không có tác dụng.

Trường hợp khó hơn là vật *đang được bám* thì nhảy đột ngột cùng khoảng cách trên ($\tau=0,2$ s). Bộ lọc hiểu bước nhảy là vận tốc nên bản đầy đủ cũng vọt lố 0,33° (X) và 0,83° (Y), so với 1,24° và 1,91° khi không bù trễ.

**Bảng 4. Vọt lố (°) / thời gian xác lập 5% (s) với bước đồng thời 15° ngang và 10° dọc, không nhiễu.**

| Biến thể | Kênh | τ = 0,1 s | 0,2 s | 0,35 s | 0,5 s |
|---|---|---|---|---|---|
| Đầy đủ | X | 0 / 2,68 | 0 / 2,78 | 0 / 2,94 | 0 / 3,07 |
| | Y | 0 / 3,15 | 0 / 3,25 | 0 / 3,40 | 0 / 3,53 |
| Không bù trễ | X | 0 / 2,33 | 0 / 1,82 | 1,45 / 2,66 | 3,89 / 6,06 |
| | Y | 0 / 2,64 | 0,13 / 2,29 | 1,20 / 5,19 | 2,52 / 8,07 |
| P thuần | X | 0 / 2,28 | 0,03 / 1,95 | 0,98 / 2,89 | 2,71 / 3,53 |
| | Y | 0,01 / 2,71 | 0,21 / 2,48 | 0,84 / 4,26 | 1,67 / 4,85 |

![Hình 4. Vật đứng yên lệch 15° ngang và 10° dọc, trễ 0,35 s, không nhiễu. Ở (b), dấu cộng là tâm ảnh và các chấm cách nhau 0,5 s, bắt đầu từ 0,5 s.](hinh/h4-buoc-nhay.svg)

**Bảng 5. So sánh khi có nhiễu.** Elip: vật chạy ±15° ngang, ±8° dọc, chu kỳ 8 s. Trường hợp xấu: bước 15°/10°, τ = 0,35 s, g = 1,3, $\tau_\psi$ = 0,4 s, $\tau_q$ = 0,25 s, nhiễu 4 điểm ảnh.

| Biến thể | Kênh | Sai số bám elip (° RMS) | Gia tốc lệnh, vật đứng yên (°/s² RMS) | Vọt lố, trường hợp xấu (°) |
|---|---|---|---|---|
| Đầy đủ | X | 6,68 ± 0,01 | 4,0 ± 0,3 | 0,65 ± 0,18 |
| | Y | 4,66 ± 0,01 | 1,10 ± 0,08 | 0,51 ± 0,11 |
| Không bù trễ | X | 6,62 ± 0,01 | 3,1 ± 0,2 | 5,51 ± 0,21 |
| | Y | 4,61 ± 0,01 | 0,90 ± 0,06 | 3,26 ± 0,16 |
| Không lọc | X | 8,77 ± 0,02 | 3,9 ± 0,3 | 1,66 ± 0,12 |
| | Y | 5,96 ± 0,01 | 0,70 ± 0,05 | 0,78 ± 0,09 |
| Không D | X | 7,59 ± 0,01 | 3,1 ± 0,2 | 0,97 ± 0,18 |
| | Y | 5,47 ± 0,01 | 0,65 ± 0,05 | 0,54 ± 0,13 |
| P thuần | X | 8,16 ± 0,01 | 3,8 ± 0,3 | 5,06 ± 0,16 |
| | Y | 5,98 ± 0,01 | 0,70 ± 0,05 | 2,76 ± 0,09 |

Bảng 5 cho thấy mỗi thành phần có vai trò riêng. Trong trường hợp xấu, bù trễ giảm vọt lố 8,5 lần ở kênh X và 6,4 lần ở kênh Y, nhưng nó không cải thiện sai số bám. Ước lượng tốc độ của vật (bộ lọc cùng số hạng D) mới làm việc đó: so với P thuần, sai số tổng giảm từ 10,1° xuống 8,1° (20%). Cái giá là lệnh kém êm hơn, rõ nhất ở kênh Y, nơi gia tốc tăng từ 0,70 lên 1,10 °/s².

![Hình 5. Hướng trục camera khi vật chạy theo elip, chu kỳ 8 s. Đoạn thẳng nối vị trí của vật và của trục camera tại cùng một thời điểm.](hinh/h5-elip.svg)

**Nguồn gốc của sai số bám.** Quỹ đạo của trục camera gần trùng với quỹ đạo của vật (Hình 5); sai số chủ yếu là do đi *sau* vật. Ở chu kỳ 8 s, kênh X chậm pha 37,2°, gồm 2,5° của bộ ước lượng (đã bù trễ ảnh) và 34,6° của luật (7) cùng vòng tốc độ yaw. Kênh Y chậm pha 46,5°, gồm 2,5° của bộ ước lượng, 26,2° của luật (8)–(9) và 17,8° của vòng tư thế. Vì vậy tăng tốc độ xử lý ảnh hầu như không giúp bám nhanh hơn. Khi chu kỳ ngắn hơn khoảng 4,9 s ở kênh X và 6,7 s ở kênh Y, việc bám còn cho sai số lớn hơn là đứng yên (Hình 3).

Tốc độ ngang lớn nhất mà vật vẫn ở trong khung hình suốt 15 s là 30 °/s với $\tau=0{,}2$ s và 29 °/s với $\tau=0{,}35$ s, tức gần đúng bằng giới hạn $r_{\max}$.

### 5.4 Tương tác giữa hai kênh

**Bảng 6. Thay đổi lớn nhất của góc thân ở một kênh do bước nhảy ở kênh kia.** Vật đang chạy theo elip; kết quả là hiệu giữa hai lần chạy có và không có bước nhảy (không nhiễu, τ = 0,2 s).

| Điều kiện | X nhảy 10°: Y đổi (°) | Y nhảy 5°: X đổi (°) |
|---|---|---|
| Khoá roll, khai báo đúng | < 0,001 | 0,16 |
| Roll tự do | 0,04 (roll 0,7°) | 0,16 |
| FOV sai, g = 1,54 | 0,02 | 0,12 |
| Góc gắn khai báo thiếu 10° | 0,11 | 0,23 |
| Không bù trễ | 0,01 | 0,19 |

Kết quả ở Bảng 6 phù hợp với mục 4.1. Khi khai báo đúng và khoá roll, bước nhảy ngang không tác động tới pitch. Chiều ngược lại còn 0,16°, do pitch làm thay đổi độ lợi $1/\cos\theta$ của yaw. Các sai lệch khai báo và roll tự do làm tương tác tăng, nhưng nó không vượt quá 0,23° trong mọi trường hợp đã thử. Với elip, chạy đồng thời cho sai số 6,67° (X) và 4,65° (Y), so với 6,70° và 4,65° khi chạy riêng từng kênh.

Khi roll tự do và vật chạy ngang đều 10 °/s ở góc ngẩng 5°, 10° và 14°, mô phỏng cho roll 0,35°, 0,69° và 0,96°; (11) cho 0,35°, 0,71° và 1,00°. Lệch pitch tương ứng không quá 0,07°. Như vậy hai kênh có thể chỉnh độc lập, và kết quả trên khung khoá roll dùng được cho trường hợp roll tự do về mặt hướng camera.

### 5.5 Độ bền vững và lựa chọn tham số

![Hình 6. Miền ổn định của hai kênh theo hệ số sai FOV g và sai số khai báo trễ δ, với τ = 0,35 s. Đường chấm ngang: g = 1,54, ứng với khai báo FOV dọc 60° khi FOV thật là 41°.](hinh/h6-on-dinh.svg)

Hình 6 so biên ổn định của mục 4.3 với mô phỏng trên lưới $(g,\delta)$. Hai cách phân loại trùng nhau ở 98,0–98,4% điểm với kênh X và 97,8–99,0% với kênh Y. Mọi điểm khác nhau đều nằm sát biên và cùng chiều: mô hình lạc quan hơn mô phỏng, nên khi sử dụng cần chừa dự trữ. Trong toàn bộ dải $\delta$ đã thử (từ −0,3 s đến dưới $\tau$), cả hai kênh ổn định tới $g=1{,}8$. Ngưỡng của trường hợp không bù trong Bảng 3 cũng được mô phỏng xác nhận: với $g=1$, cả hai kênh còn tắt dần ở $\tau=1{,}0$ s và dao động tăng dần ở 1,05 s; với $g=1{,}54$, khoảng chuyển tiếp là 0,55–0,60 s ở kênh X và 0,50–0,55 s ở kênh Y.

Ổn định chưa đủ để có đáp ứng tốt. Với $\tau=0{,}35$ s và $g=1{,}54$, bước 15°/10° gây vọt lố 0° (X) và 0,21° (Y) nếu tuổi ảnh đúng, nhưng 1,99° và 1,47° nếu tuổi ảnh khai báo thiếu 0,17 s. Hai loại sai số này làm nặng thêm lẫn nhau.

Kết luận về bù trễ ít nhạy với giả định về quadrotor. Khi $\tau_\psi$ thay đổi từ 0,08 đến 0,4 s và $\tau_q$ từ 0,04 đến 0,25 s, bản không bù vọt lố 0,67–3,45° ở kênh X và 1,06–1,89° ở kênh Y. Bản đầy đủ chỉ vọt lố ở một trường hợp, 0,33° ở kênh X khi $\tau_\psi=0{,}4$ s; đây là vọt lố của bản thân luật yaw vì $K_p^{\psi}\tau_\psi=0{,}4>1/4$ (mục 4.2). Tăng $K_\theta$ lên 4 s⁻¹ giảm sai số bám của kênh Y từ 4,65° xuống 4,09° mà không đụng tới bộ điều khiển FollowMe.

![Hình 7. Đánh đổi giữa bám nhanh và lệnh êm trên 75 bộ tham số cho mỗi kênh. Cỡ điểm tăng theo Tf (0,15; 0,25; 0,4 s). Màu: vọt lố khi τ = 0,35 s, g = 1,54 và các vòng tốc độ chậm (0,4 s và 0,25 s).](hinh/h7-danh-doi.svg)

Hình 7 quét ba tham số cho hai kênh: $K_p$ từ 0,5 đến 3 s⁻¹, $K_d$ từ 0 đến 1, và $T_f$ bằng 0,15; 0,25 và 0,4 s. Tăng $K_p$ giảm sai số bám nhưng làm vọt lố tăng nhanh khi tham số camera sai: với $K_p\ge2$, vọt lố ít nhất là 3,3° ở kênh X và 2,96° ở kênh Y, so với 1,31° và 1,18° ở bộ mặc định. Hướng tốt hơn là tăng số hạng D và lọc nhẹ hơn. Bộ A ($K_p=1$ ở cả hai kênh, $K_d^{\psi}=0{,}5$, $K_d^{\theta}=1$, $T_f=0{,}15$ s) cho kết quả ở Bảng 7.

**Bảng 7. Bộ mặc định và bộ A**, cùng điều kiện nhiễu như Bảng 5.

| Chỉ số | Mặc định | Bộ A |
|---|---|---|
| Sai số tổng khi bám elip | 8,11° | 6,02° (−26%) |
| Sai số kênh X / Y | 6,68° / 4,66° | 4,79° / 3,69° |
| Gia tốc lệnh X / Y, vật đứng yên | 4,0 / 1,1 °/s² | 10,7 / 3,0 °/s² |
| Vọt lố X / Y, điều kiện Hình 7 | 1,31° / 1,18° | 0,12° / 1,21° |
| $g$ tới hạn X / Y, $\tau=0,35$ s | 2,58 / 2,26 | 2,20 / 1,96 |

Bộ A bám tốt hơn ở cả hai kênh, với giá là gia tốc lệnh do nhiễu tăng khoảng 2,7 lần và biên ổn định hẹp lại. Ở kênh Y, trục camera còn đi quá biên độ của vật nhiều hơn (Hình 5). Đây là hướng chỉnh nên thử đầu tiên khi đã đo được mức nhiễu thật.

### 5.6 Tần số ảnh và mất vật

Sai số tổng chỉ giảm từ 8,11° ở 8 Hz xuống 8,03° ở 30 Hz (Hình 8a), phù hợp với phân tích nguồn gốc sai số ở trên. Ngược lại, dưới 4 Hz chu kỳ ảnh vượt ngưỡng mất vật 300 ms và bộ điều khiển liên tục rơi khỏi trạng thái bám: sai số tổng lên 10,9° ở 3 Hz và 12,6° ở 2 Hz, trong khi đứng yên hoàn toàn cho khoảng 12°. Ngưỡng này có ý nghĩa thực tế: trên thiết bị, giai đoạn phát hiện vật trước khi khoá chỉ đạt khoảng 1 Hz.

![Hình 8. (a) Sai số bám elip theo tần số ảnh. (b) Góc thân khi vật bị che 1,5 s từ t = 11 s (vùng xám). Đường chấm: góc của vật; đường đứt: pitch khi không giữ góc.](hinh/h8-khung-hinh.svg)

Mất ngẫu nhiên 20% số khung làm sai số tổng tăng nhẹ lên 8,60°, nhưng gia tốc lệnh tăng từ 15 lên 39 °/s² ở kênh X và từ 4,2 lên 5,9 °/s² ở kênh Y do các lần mất nhiều khung liên tiếp. Khi vật bị che 1,5 s, cả hai kênh giữ hướng cuối rồi bám lại êm (Hình 8b).

Giữ pitch có lợi hay không tuỳ chuyển động của vật (Bảng 8). Với vật đứng yên, giữ góc loại bỏ hẳn cú lắc của thân nếu vật mất không quá $T_h$ + 0,3 s. Với vật chạy elip quanh đường ngang, giữ góc làm sai số tăng, vì vật rời khỏi hướng cũ còn đường ngang là vị trí trung bình của nó. Mặc định 2 s được chọn cho vật chuyển động chậm trên khung thử.

**Bảng 8. Ảnh hưởng của $T_h$ khi mất vật.** Đứng yên ở 10°: độ lắc của thân. Elip: sai số RMS kênh Y từ lúc mất tới 2 s sau khi thấy lại, gộp 16 pha.

| Mất vật | Đứng yên, $T_h$ = 0 / 1 / 2 s | Elip, $T_h$ = 0 / 1 / 2 s |
|---|---|---|
| 0,5 s | 1,8° / 0° / 0° | 4,9° / 5,3° / 5,3° |
| 1 s | 4,6° / 0° / 0° | 4,9° / 5,9° / 5,9° |
| 2 s | 8,0° / 4,6° / 0° | 5,1° / 6,2° / 7,2° |

### 5.7 Giới hạn khi bay tự do

Khi quadrotor không bị giữ, kênh X không đổi bản chất vì yaw không sinh lực ngang, nhưng nghiêng pitch sinh gia tốc ngang. Gọi $d$ là khoảng cách ngang và $h$ là độ cao của vật so với quadrotor. Nếu yaw đã hướng về vật, độ cao được giữ lý tưởng và $\theta=E=\arctan(h/d)$ thì:

$$\ddot d=G\tan\theta=\frac{G\,h}{d} \tag{16}$$

với $G$ là gia tốc trọng trường. Phương trình không có điểm cân bằng khi $h\neq0$: vật ở cao hơn thì quadrotor lùi ra xa mãi, vật ở thấp hơn thì nó lao tới. Hình 9 xác nhận bằng mô phỏng với đầy đủ hai kênh và các giới hạn: với $h=-1$ m, quadrotor chỉ còn cách vật 0,3 m sau 2,8 s và đạt tốc độ 3,4 m/s; với $h=+1$ m, nó lùi 21 m trong 6 s.

Khi $h=0$, quadrotor không phản ứng với việc vật ra xa: vật đi xa dần 0,5 m/s thì sau 6 s khoảng cách tăng từ 3 lên 6 m, và quadrotor vẫn đứng yên tại chỗ dù vật luôn ở giữa ảnh. Nói cách khác, bám đủ hai trục ảnh chỉ giữ được *hướng*, không giữ được *khoảng cách*. Đây là giới hạn về cấu trúc, không sửa được bằng cách chỉnh hệ số. Bay tự do cần một kênh điều khiển khoảng cách riêng, ví dụ dựa trên kích thước vật trong ảnh.

![Hình 9. Khoảng cách ngang tới vật khi bay tự do ở độ cao không đổi, bắt đầu ở 3 m và lệch ngang 10°. Hai đường ứng với vật thấp hơn dừng khi còn cách vật 0,3 m.](hinh/h9-bay-tu-do.svg)

## 6. Thảo luận

**Ý nghĩa của phép đổi hướng.** Tham chiếu phép đo về tư thế lúc chụp mang lại hai lợi ích cùng lúc: loại trễ ảnh khỏi điều kiện ổn định của từng kênh, và tách hai kênh khỏi nhau. Nhờ vậy, bài toán hai trục rút về hai bài toán một trục có cùng dạng (13), và có thể chỉnh từng kênh riêng.

**Kênh nào giới hạn hệ thống.** Kênh Y chậm pha hơn, có biên ổn định theo $g$ hẹp hơn và bị chặn ở ±15°, do có thêm vòng tư thế. Kênh X chiếm phần lớn sai số tổng trong thí nghiệm elip vì biên độ ngang lớn hơn, và là kênh có $K_d$ mặc định thấp. Bù trễ và bám nhanh là hai vấn đề khác nhau: bù trễ tránh vọt lố nhưng không tự làm hệ bám nhanh hơn. Muốn bám nhanh hơn, thứ tự hợp lý là: đo FOV và độ trễ thật; tăng $K_d$ ở cả hai kênh và giảm $T_f$; chỉnh $K_\theta$ của vòng tư thế; chỉ sau đó mới tăng $K_p$, với điều kiện $K_p^{\psi}\tau_\psi\le1/4$ cho kênh X.

**Hạn chế.** Kết quả của bài báo cần được đọc cùng các giới hạn sau:

- *Chưa có thực nghiệm.* Phiên bản được đánh giá chưa được nạp vào phần cứng. Trên thiết bị, mới xác nhận được đường truyền và việc phiên bản cũ hơn vào đúng trạng thái bám.
- *Mô hình quadrotor đơn giản.* Các vòng tốc độ góc được coi là bậc nhất và độc lập. Mô phỏng bỏ qua bão hoà motor, ma sát và độ đàn hồi của khung thử, sai số ước lượng tư thế, cũng như sự phụ thuộc của độ lợi vào ga, vốn quan trọng khi ga do phi công đặt. Yaw của quadrotor chỉ dựa vào mô men cản của cánh, nên $\tau_\psi$ thật có thể lớn hơn giả định và dễ bão hoà hơn; đây cũng là một đường tương tác giữa hai kênh chưa được xét.
- *Tham số camera chưa đo.* FOV, độ trễ và mức nhiễu là giá trị danh định hoặc giả định. Méo thấu kính chưa được xử lý, và hai trục được giả định có cùng hệ số sai $g$.
- *Trôi yaw.* Phương vị được đo so với yaw ước lượng của firmware. Trôi chậm tự triệt tiêu trong hiệu $\hat A-\psi$, nhưng yaw nhảy đột ngột, chẳng hạn do nhiễu từ, chưa được xét.

**Thực nghiệm cần làm.** Sau khi kiểm tra chiều điều khiển của cả hai kênh với cánh đã tháo, trên khung thử cần: đo FOV ngang và dọc bằng vật ở vị trí biết trước; đo độ trễ bằng cách so tuổi ảnh với một tín hiệu chuẩn; lặp lại bước nhảy từng trục rồi cả hai trục, có và không bù trễ; và ghi lại $r_c$, $\psi$, $\theta_c$, $\theta$ để ước lượng $\tau_\psi$, $\tau_q$ và kiểm tra Bảng 4. Hai dự đoán dễ kiểm chứng nhất của bài báo là: tắt bù trễ sẽ gây vọt lố rõ ở cả yaw và pitch, còn bật thì không; và một bước nhảy ngang hầu như không làm pitch thay đổi.

## 7. Kết luận

Bài báo đã trình bày và phân tích một bộ điều khiển giữ vật ở giữa ảnh theo cả hai trục bằng yaw và pitch, chạy trên firmware LibrePilot. Bằng cách tham chiếu mỗi phép đo về tư thế tại lúc chụp ảnh, bộ điều khiển loại chuyển động của chính quadrotor khỏi phép đo. Nhờ đó, khi tham số khai báo đúng, trễ ảnh không gây mất ổn định và hai kênh gần như không tác động lên nhau; khi khai báo sai, biên ổn định của từng kênh tính được bằng một mô hình khớp chặt với mô phỏng. Phân tích cũng chỉ ra giới hạn hiện tại: bám vật chuyển động còn chậm do luật điều khiển và các vòng bên trong, và chế độ này giữ được hướng nhưng không giữ được khoảng cách khi bay tự do. Các bước tiếp theo là kiểm chứng trên khung thử, chỉnh $K_d$ và $T_f$ theo nhiễu đo được, và bổ sung điều khiển khoảng cách.

## Tính sẵn có của mã nguồn và dữ liệu

Mã mô phỏng, mô hình giải tích, kịch bản vẽ hình và số liệu (`hinh/ket-qua.json`) nằm cùng thư mục với bài báo; cách chạy lại ghi trong `README.md`.

## Tài liệu tham khảo

[1] J. Redmon, S. Divvala, R. Girshick, A. Farhadi, "You Only Look Once: Unified, real‑time object detection," *Proc. IEEE Conf. Computer Vision and Pattern Recognition (CVPR)*, 2016, tr. 779–788.

[2] G. R. Bradski, "Computer vision face tracking for use in a perceptual user interface," *Intel Technology Journal*, Q2, 1998.

[3] F. Chaumette, S. Hutchinson, "Visual servo control, Part I: Basic approaches," *IEEE Robotics & Automation Magazine*, 13(4), tr. 82–90, 2006.

[4] T. Hamel, R. Mahony, "Visual servoing of an under‑actuated dynamic rigid‑body system: An image‑based approach," *IEEE Trans. Robotics and Automation*, 18(2), tr. 187–198, 2002.

[5] D. Zheng, H. Wang, J. Wang, S. Chen, W. Chen, X. Liang, "Image‑based visual servoing of a quadrotor using virtual camera approach," *IEEE/ASME Trans. Mechatronics*, 22(2), tr. 972–982, 2017.

[6] J. Pestana, J. L. Sanchez‑Lopez, S. Saripalli, P. Campoy, "Computer vision based general object following for GPS‑denied multirotor unmanned vehicles," *Proc. American Control Conference (ACC)*, 2014, tr. 1886–1891.

[7] D. Falanga, S. Kim, D. Scaramuzza, "How fast is too fast? The role of perception latency in high‑speed sense and avoid," *IEEE Robotics and Automation Letters*, 4(2), tr. 1884–1891, 2019.

[8] O. J. M. Smith, "Closer control of loops with dead time," *Chemical Engineering Progress*, 53(5), tr. 217–219, 1957.

[9] P. R. Kalata, "The tracking index: A generalized parameter for α‑β and α‑β‑γ target trackers," *IEEE Trans. Aerospace and Electronic Systems*, AES‑20(2), tr. 174–182, 1984.
